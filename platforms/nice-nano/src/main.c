#include <stdlib.h>
#include <string.h>
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/pwm.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/sys/ring_buffer.h>
#include <hal/nrf_power.h>
#include "speaker.h"
#include <lc3.h>

#define CUE_SINK_SERVICE BT_UUID_128_ENCODE(0x8642b24a, 0xbe7c, 0x4ec0, 0xabc6, 0x065c43920003)
#define CUE_WRITE_UUID BT_UUID_128_ENCODE(0x8642b24a, 0xbe7c, 0x4ec0, 0xabc6, 0x065c43920002)

static uint32_t now_us(void)
{
    return (uint32_t)k_ticks_to_us_floor64(k_uptime_ticks());
}
static atomic_t audio_frames, audio_errors, audio_chunks, audio_peak;
struct yacht_audio_trace { uint16_t seq; uint32_t rx, decoded, start; };
static struct yacht_audio_trace audio_trace[32];
static struct k_spinlock audio_trace_lock;

enum { LC3_PACKET_BYTES = 125, LC3_CHANNEL_BYTES = 60, LC3_SAMPLES = 360 };
static atomic_t lc3_received, lc3_decoded, lc3_gaps, lc3_errors;
static atomic_t lc3_late, lc3_decode_max, lc3_stereo;
static lc3_decoder_mem_48k_t lc3_memory[2];

struct encoded_cue {
    uint8_t data[CUE_BYTES];
    uint16_t sequence, length;
    uint32_t received;
    atomic_val_t connection;
};
K_MSGQ_DEFINE(decode_queue, sizeof(struct encoded_cue), 4, 4);
static atomic_t connection_epoch, decode_drops;

static ssize_t audio_write(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                           const void *data, uint16_t len, uint16_t offset, uint8_t flags)
{
    ARG_UNUSED(conn);
    ARG_UNUSED(attr);
    ARG_UNUSED(flags);
    const uint8_t *value = data;
    if (offset || (len != CUE_BYTES + 3 && len != LC3_PACKET_BYTES + 3) || value[2] != 0) {
        atomic_inc(&audio_errors);
        return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
    }
    struct encoded_cue cue = {
        .sequence = sys_get_le16(value),
        .length = len - 3,
        .received = now_us(),
        .connection = atomic_get(&connection_epoch),
    };
    memcpy(cue.data, value + 3, cue.length);
    if (cue.length == LC3_PACKET_BYTES) atomic_inc(&lc3_received);
    if (k_msgq_put(&decode_queue, &cue, K_NO_WAIT)) atomic_inc(&decode_drops);
    return len;
}

static void decode_audio(void *a, void *b, void *c)
{
    ARG_UNUSED(a);
    ARG_UNUSED(b);
    ARG_UNUSED(c);
    lc3_decoder_t decoder[2] = {0};
    atomic_val_t decoder_epoch = -1;
    uint16_t last_sequence = 0;
    unsigned decoder_rate = 0;
    for (;;) {
        struct encoded_cue cue;
        k_msgq_get(&decode_queue, &cue, K_FOREVER);
        const uint8_t *packet = cue.data;
        unsigned first = 0, second = 0;
        for (unsigned i = 0; i < cue.length - 2u; ++i) {
            first += packet[i];
            second += first;
        }
        const bool is_lc3 = cue.length == LC3_PACKET_BYTES && (packet[0] == 4 || packet[0] == 5);
        const bool is_cue = cue.length == CUE_BYTES && packet[0] == 2 && packet[5] <= 88;
        if ((!is_lc3 && !is_cue) || sys_get_le16(packet + 1) != cue.sequence ||
            first % 255 != packet[cue.length - 2] || second % 255 != packet[cue.length - 1]) {
            atomic_inc(&audio_errors);
            continue;
        }
        if (is_lc3) {
            const unsigned rate = packet[0] == 5 ? 32000 : 48000;
            const unsigned samples = rate * 3 / 400;
            bool reset = decoder_epoch != cue.connection || !decoder[0] || rate != decoder_rate;
            if (!reset && (uint16_t)(cue.sequence - last_sequence) != 1) {
                atomic_add(&lc3_gaps, (uint16_t)(cue.sequence - last_sequence - 1));
                reset = true;
            }
            if (reset) {
                for (unsigned ch = 0; ch < 2; ++ch)
                    decoder[ch] = lc3_setup_decoder(7500, rate, 0, &lc3_memory[ch]);
                decoder_epoch = cue.connection;
                decoder_rate = rate;
            }
            last_sequence = cue.sequence;
            int16_t pcm[LC3_SAMPLES * 2];
            const uint32_t start = k_cycle_get_32();
            int left = lc3_decode(decoder[0], packet + 3, LC3_CHANNEL_BYTES,
                                  LC3_PCM_FORMAT_S16, pcm, 2);
            int right = lc3_decode(decoder[1], packet + 3 + LC3_CHANNEL_BYTES,
                                   LC3_CHANNEL_BYTES, LC3_PCM_FORMAT_S16, pcm + 1, 2);
            const uint32_t decode_us = k_cyc_to_us_floor32(k_cycle_get_32() - start);
            if (decode_us >= 7500) atomic_inc(&lc3_late);
            if (decode_us > atomic_get(&lc3_decode_max)) atomic_set(&lc3_decode_max, decode_us);
            if (left || right) {
                atomic_inc(&lc3_errors);
                continue;
            }
            if (cue.connection != atomic_get(&connection_epoch)) continue;
            for (unsigned i = 0; i < samples; ++i) {
                if (pcm[2 * i] != pcm[2 * i + 1]) {
                    atomic_inc(&lc3_stereo);
                    break;
                }
            }
            atomic_inc(&lc3_decoded);
            speaker_queue_stereo(pcm, samples, cue.sequence);
            continue;
        }

        struct cue_ima ima = { .predictor = (int16_t)sys_get_le16(packet + 3), .index = packet[5] };
        int16_t pcm[CUE_SAMPLES] = {ima.predictor};
        int peak = abs(ima.predictor);
        for (unsigned i = 1; i < CUE_SAMPLES; ++i) {
            unsigned code = packet[6 + (i - 1) / 2];
            code = ((i & 1) ? code : code >> 4) & 15;
            pcm[i] = cue_ima_decode(&ima, code);
            peak = MAX(peak, abs(pcm[i]));
        }
        if (cue.connection != atomic_get(&connection_epoch)) continue;

        atomic_set(&audio_peak, peak);
        atomic_inc(&audio_chunks);
        atomic_inc(&audio_frames);
        k_spinlock_key_t key = k_spin_lock(&audio_trace_lock);
        audio_trace[cue.sequence % ARRAY_SIZE(audio_trace)] =
            (struct yacht_audio_trace){.seq = cue.sequence, .rx = cue.received, .decoded = now_us()};
        k_spin_unlock(&audio_trace_lock, key);
        speaker_queue(pcm, cue.sequence);
    }
}
K_THREAD_DEFINE(audio_decode_tid, 16384, decode_audio, NULL, NULL, NULL, 5, 0, 0);

void speaker_trace(uint16_t sequence, uint32_t started_us)
{
    k_spinlock_key_t key = k_spin_lock(&audio_trace_lock);
    struct yacht_audio_trace *item = &audio_trace[sequence % ARRAY_SIZE(audio_trace)];
    if (item->decoded && item->seq == sequence) item->start = started_us;
    k_spin_unlock(&audio_trace_lock, key);
}

static void report_audio_trace(bool clear)
{
    if (clear) {
        k_spinlock_key_t key = k_spin_lock(&audio_trace_lock);
        memset(audio_trace, 0, sizeof(audio_trace));
        k_spin_unlock(&audio_trace_lock, key);
        printk("YATRACECLEAR OK\n");
        return;
    }
    for (unsigned i = 0; i < ARRAY_SIZE(audio_trace); ++i) {
        k_spinlock_key_t key = k_spin_lock(&audio_trace_lock);
        struct yacht_audio_trace item = audio_trace[i];
        k_spin_unlock(&audio_trace_lock, key);
        if (item.decoded) printk("YA %u %u %u\n", item.seq, item.rx, item.decoded);
        if (item.start) printk("YP %u %u\n", item.seq, item.start);
    }
    printk("YATRACE END\n");
}


static atomic_t connected, audio_characteristic_read;

static ssize_t audio_read_ready(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                void *buf, uint16_t len, uint16_t offset)
{
    atomic_set(&audio_characteristic_read, 1);
    const uint8_t status[] = {1, speaker_is_ready()};
    return bt_gatt_attr_read(conn, attr, buf, len, offset, status, sizeof(status));
}

BT_GATT_SERVICE_DEFINE(cue_service, BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(CUE_SINK_SERVICE)),
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(CUE_WRITE_UUID),
                           BT_GATT_CHRC_WRITE_WITHOUT_RESP | BT_GATT_CHRC_READ,
                           BT_GATT_PERM_WRITE | BT_GATT_PERM_READ,
                           audio_read_ready, audio_write, NULL));

static const struct bt_data advertising[] = {
    BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, CUE_SINK_SERVICE),
};

static atomic_t interval_us, phy, advertising_requested;
static struct bt_gatt_exchange_params mtu;
static const struct pwm_dt_spec status_led = PWM_DT_SPEC_GET(DT_ALIAS(pwm_led0));

enum led_state { LED_IDLE, LED_ADVERTISING, LED_CONNECTING, LED_CONNECTED };

static enum led_state led_state(void)
{
    if (atomic_get(&connected)) {
        return atomic_get(&audio_characteristic_read) && speaker_is_ready()
            ? LED_CONNECTED : LED_CONNECTING;
    }
    return atomic_get(&advertising_requested) ? LED_IDLE : LED_ADVERTISING;
}

static void update_status_led(void)
{
    if (!pwm_is_ready_dt(&status_led)) return;
    static const uint16_t periods[] = {3000, 300, 100, 0};
    static unsigned previous = 256;
    const uint32_t period = periods[led_state()];
    unsigned level = 255;
    if (period) {
        const uint32_t phase = k_uptime_get_32() % period;
        level = 0x8f * MIN(phase, period - phase) / (period / 2);
    }
    if (level != previous &&
        !pwm_set_dt(&status_led, PWM_USEC(1000), PWM_USEC(1000) * level / 255))
        previous = level;
}
static void exchanged(struct bt_conn *conn, uint8_t status, struct bt_gatt_exchange_params *params)
{
    ARG_UNUSED(conn);
    ARG_UNUSED(status);
    ARG_UNUSED(params);
}
static void on_connected(struct bt_conn *conn, uint8_t status)
{
    if (status) {
        atomic_set(&advertising_requested, 1);
        return;
    }
    atomic_set(&connected, 1);
    struct bt_conn_info info;
    if (!bt_conn_get_info(conn,&info)) atomic_set(&interval_us, info.le.interval_us);
    atomic_set(&phy, BT_GAP_LE_PHY_1M);
    mtu.func = exchanged;
    bt_gatt_exchange_mtu(conn,&mtu);
}
static void on_disconnected(struct bt_conn *conn, uint8_t reason)
{
    ARG_UNUSED(conn);
    ARG_UNUSED(reason);
    atomic_clear(&connected);
    atomic_clear(&audio_characteristic_read);
    atomic_inc(&connection_epoch);
    k_msgq_purge(&decode_queue);
    speaker_reset();
    atomic_clear(&interval_us);
    atomic_clear(&phy);
    atomic_set(&advertising_requested, 1);
}
static void on_phy(struct bt_conn *conn, struct bt_conn_le_phy_info *info)
{
    ARG_UNUSED(conn);
    atomic_set(&phy, info->rx_phy);
}
static void on_params(struct bt_conn *conn, uint16_t interval, uint16_t latency, uint16_t timeout)
{
    ARG_UNUSED(conn);
    ARG_UNUSED(latency);
    ARG_UNUSED(timeout);
    atomic_set(&interval_us, interval*1250);
}
BT_CONN_CB_DEFINE(cue_callbacks)={
    .connected=on_connected, .disconnected=on_disconnected,
    .le_phy_updated=on_phy, .le_param_updated=on_params,
};

static void command(const char *cmd)
{
    if (!strcmp(cmd,"LC3?")) {
        printk("LC3SINK rx=%ld decoded=%ld gaps=%ld errors=%ld late=%ld max_us=%ld stereo=%ld\n",
               (long)atomic_get(&lc3_received), (long)atomic_get(&lc3_decoded),
               (long)atomic_get(&lc3_gaps), (long)atomic_get(&lc3_errors),
               (long)atomic_get(&lc3_late), (long)atomic_get(&lc3_decode_max),
               (long)atomic_get(&lc3_stereo));
    } else if (!strcmp(cmd,"AUDIO?")) {
        printk("YAUDIO frames=%ld chunks=%ld errors=%ld peak=%ld decode_drop=%ld\n",
                (long)atomic_get(&audio_frames),(long)atomic_get(&audio_chunks),
                (long)atomic_get(&audio_errors),(long)atomic_get(&audio_peak),
                (long)atomic_get(&decode_drops));
    } else if (!strcmp(cmd,"PLAY?")) {
        speaker_report();
    } else if (!strcmp(cmd,"PLAY ON") || !strcmp(cmd,"PLAY OFF")) {
        speaker_enable(!strcmp(cmd,"PLAY ON"));
        speaker_report();
    } else if (!strcmp(cmd,"LED?")) {
        static const char *const states[] = {"idle", "advertising", "connecting", "connected"};
        printk("LED state=%s pwm=%u\n", states[led_state()], pwm_is_ready_dt(&status_led));
    } else if (!strcmp(cmd,"SINK?")) {
        printk("SINK interval_us=%ld phy=%ld\n",(long)atomic_get(&interval_us),(long)atomic_get(&phy));
    } else if (!strcmp(cmd,"YATRACE") || !strcmp(cmd,"YATRACECLEAR")) {
        report_audio_trace(!strcmp(cmd,"YATRACECLEAR"));
    } else if (!strcmp(cmd,"T")) {
        printk("STIME %u\n",now_us());
    } else if (!strcmp(cmd,"UF2")) {
        NRF_POWER->GPREGRET=0x57;
        sys_reboot(SYS_REBOOT_COLD);
    }
}
RING_BUF_DECLARE(console_rx, 256);
static void console_irq(const struct device *console, void *unused)
{
    ARG_UNUSED(unused);
    uint8_t data[32];
    if (!uart_irq_update(console)) return;
    while (uart_irq_rx_ready(console)) {
        int count = uart_fifo_read(console, data, sizeof(data));
        if (count <= 0) break;
        ring_buf_put(&console_rx, data, count);
    }
}
int main(void)
{
    const struct device *console=DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
    int result=bt_enable(NULL);
    if (result || !device_is_ready(console)) return result ? result : -ENODEV;
    result = uart_irq_callback_user_data_set(console, console_irq, NULL);
    if (result) return result;
    uart_irq_rx_enable(console);
    result = speaker_start();
    if (result) printk("I2S START ERROR %d\n", result);
    atomic_set(&advertising_requested,1);
    char line[32];
    unsigned used=0;
    for (;;) {
        if (atomic_cas(&advertising_requested,1,0)) {
            result=bt_le_adv_start(BT_LE_ADV_CONN_FAST_1,advertising,ARRAY_SIZE(advertising),NULL,0);
            if (result && result!=-EALREADY) atomic_set(&advertising_requested,1);
        }
        unsigned char c;
        while (ring_buf_get(&console_rx, &c, 1)) {
            if (c=='\r' || c=='\n') {
                if (used) { line[used]=0; command(line); used=0; }
            } else if (used+1<sizeof(line)) line[used++]=c;
            else used=0;
        }
        update_status_led();
        k_sleep(K_MSEC(5));
    }
}
