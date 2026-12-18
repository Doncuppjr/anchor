#if defined(CONFIG_BOARD_XIAO_NRF54L15)
#include "phone_cue.h"
#endif
#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/hwinfo.h>
#include <zephyr/sys/ring_buffer.h>
#include <zephyr/sys/reboot.h>
#include <zephyr/sys/printk.h>
#include <zephyr/init.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <stdlib.h>
#include <zephyr/sys/byteorder.h>
#include <hal/nrf_ficr.h>
#include <hal/nrf_power.h>
#include <hal/nrf_gpio.h>
#include <zephyr/sys/poweroff.h>
#include <zephyr/drivers/pwm.h>
#include <string.h>
#include <errno.h>
#include "trainer.h"

#define ANCHOR_NRF54 (IS_ENABLED(CONFIG_BOARD_XIAO_NRF54L15) || IS_ENABLED(CONFIG_BOARD_XIAO_NRF54LM20A))
static int start_bluetooth(void)
{
 int err = bt_enable(NULL);
 if (err) {
  return err;
 }

#if defined(CONFIG_BT_SHORTER_CONNECTION_INTERVALS)
 uint16_t minimum_us;
 err = bt_conn_le_read_min_conn_interval(&minimum_us);
 if (!err) {
  const uint16_t trainer_min_us = ANCHOR_NRF54 ?
                                 MAX(minimum_us, 2500u) : minimum_us;
  const struct bt_conn_le_conn_rate_param params = {
   .interval_min_125us = trainer_min_us / 125,
   .interval_max_125us = 60,
   .subrate_min = 1,
   .subrate_max = 1,
   .supervision_timeout_10ms = 400,
   .min_ce_len_125us = BT_HCI_LE_SCI_CE_LEN_MIN_125US,
   .max_ce_len_125us = BT_HCI_LE_SCI_CE_LEN_MAX_125US,
  };
  err = bt_conn_le_conn_rate_set_defaults(&params);
  printk("SCI controller_min_us=%u trainer_min_us=%u defaults=%d\n", minimum_us, trainer_min_us, err);
 } else {
  printk("SCI read minimum=%d\n", err);
 }
#endif

 return 0;
}

#if defined(CONFIG_BOARD_XIAO_NRF54L15)
#define ANCHOR_ENABLE_PORT DT_NODELABEL(gpio1)
#define ANCHOR_ENABLE_PIN 4  /* XIAO D0 */
#define ANCHOR_UART_NODE DT_NODELABEL(uart00)
#elif ANCHOR_NRF54
#define ANCHOR_ENABLE_PORT DT_NODELABEL(gpio1)
#define ANCHOR_ENABLE_PIN 0  /* XIAO D0 */
#define ANCHOR_UART_NODE DT_NODELABEL(uart21)
#else
#define ANCHOR_ENABLE_PORT DT_NODELABEL(gpio0)
#define ANCHOR_ENABLE_PIN 2
#define ANCHOR_UART_NODE DT_NODELABEL(uart0)
static uint32_t startup_gp, startup_gp2, startup_reset;
static int capture_boot_regs(void){startup_gp=NRF_POWER->GPREGRET;startup_gp2=NRF_POWER->GPREGRET2;startup_reset=NRF_POWER->RESETREAS;NRF_POWER->RESETREAS=startup_reset;return 0;}
SYS_INIT(capture_boot_regs, PRE_KERNEL_1, 0);
#endif
static const struct device *console=DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static const struct device *enable_gpio=DEVICE_DT_GET(ANCHOR_ENABLE_PORT);
#if !defined(CONFIG_BOARD_XIAO_BLE) && !ANCHOR_NRF54
static const struct device *gpio0=DEVICE_DT_GET(DT_NODELABEL(gpio0));
#endif
static int bt_enable_level=-1;
static int heartbeat_result=-1;
#if defined(CONFIG_BOARD_XIAO_BLE) || ANCHOR_NRF54
static int vcc_enable_init(void){return 0;}
#if defined(CONFIG_BOARD_XIAO_BLE)
static int vcc_set(int level){ARG_UNUSED(level);return -ENOTSUP;}
static int vcc_level(void){return -ENOTSUP;}
#endif
#else
static int vcc_enable_init(void){if(!device_is_ready(gpio0))return -ENODEV;return gpio_pin_configure(gpio0,13,GPIO_OUTPUT_ACTIVE);}
static int vcc_set(int level){return gpio_pin_set(gpio0,13,level);}
static int vcc_level(void){return (NRF_P0->OUT>>13)&1;}
#endif
#if defined(CONFIG_BOARD_XIAO_NRF54LM20A)
static const struct device *led_pwm=DEVICE_DT_GET(DT_NODELABEL(pwm20));
#elif defined(CONFIG_BOARD_XIAO_BLE)
static const struct device *led_pwm=DEVICE_DT_GET(DT_NODELABEL(pwm0));
#else
static const struct gpio_dt_spec status_led=GPIO_DT_SPEC_GET(DT_ALIAS(led0),gpios);
#endif
static atomic_t link_state, stream_ready, sleep_pending, wake_pulse, update_led, error_led;
#if defined(CONFIG_BOARD_XIAO_BLE) || defined(CONFIG_BOARD_XIAO_NRF54LM20A)
#define LED_PERIOD PWM_USEC(1000)
static void led_pwm_set(unsigned channel,unsigned level){
 pwm_set(led_pwm,channel,LED_PERIOD,LED_PERIOD*level/255,PWM_POLARITY_INVERTED);
}
static unsigned breathe(uint32_t now,unsigned period,unsigned peak){
 unsigned phase=now%period, half=period/2;
 return peak*(phase>half?period-phase:phase)/half;
}
static int led_init(void){return device_is_ready(led_pwm)?0:-ENODEV;}
static void leds_tick(void){
 uint32_t now=k_uptime_get_32();int state=atomic_get(&link_state);
 unsigned red=0,green=0,blue=breathe(now,3000,0x8f);
 if(state==1)green=breathe(now,300,0x8f);
 else if(state==3)green=breathe(now,100,0x8f);
 else if(state==2)green=255;
 if(atomic_get(&update_led))red=breathe(now,100,0x4f);
 else if(atomic_get(&sleep_pending)||atomic_get(&error_led))red=breathe(now,300,0x4f);
 else if(atomic_get(&wake_pulse))red=0x4f;
#if ANCHOR_NRF54
 led_pwm_set(0,red);led_pwm_set(1,blue);led_pwm_set(2,green);
#else
 led_pwm_set(0,red);led_pwm_set(1,green);led_pwm_set(2,blue);
#endif
}
#if defined(CONFIG_BOARD_XIAO_BLE) || ANCHOR_NRF54
static void leds_off(void){for(unsigned i=0;i<3;i++)led_pwm_set(i,0);}
#endif
#else
static int led_init(void){if(!gpio_is_ready_dt(&status_led))return -ENODEV;return gpio_pin_configure_dt(&status_led,GPIO_OUTPUT_INACTIVE);}
static void leds_tick(void){
 int state=atomic_get(&link_state);
 bool attention=atomic_get(&update_led) || atomic_get(&error_led);
 unsigned half_period=attention ? 100 : 500;
 gpio_pin_set_dt(&status_led,(!attention && state==2) || (k_uptime_get_32()/half_period)%2);
}
#if ANCHOR_NRF54
static void leds_off(void){gpio_pin_set_dt(&status_led,0);}
#endif
#endif
static int board_power_init(void){
 int e=vcc_enable_init();if(e)return e;
 e=led_init();
 return e;
}
SYS_INIT(board_power_init,POST_KERNEL,90);
#if !ANCHOR_NRF54
#define printk(...) do {uint32_t dtr=0;if(device_is_ready(console)&&!uart_line_ctrl_get(console,UART_LINE_CTRL_DTR,&dtr)&&dtr)printk(__VA_ARGS__);} while(0)
#endif
static int bt_enable_init(void){if(!device_is_ready(enable_gpio))return -ENODEV;return gpio_pin_configure(enable_gpio,ANCHOR_ENABLE_PIN,GPIO_INPUT | GPIO_PULL_UP);}
static int bt_enable_read(void){return gpio_pin_get(enable_gpio,ANCHOR_ENABLE_PIN);}
RING_BUF_DECLARE(rx,256);
static struct bt_conn *peer;
static struct bt_gatt_discover_params disc;
static struct bt_gatt_subscribe_params sub;
static struct bt_uuid_16 service=BT_UUID_INIT_16(0xfff0);
static struct bt_uuid_16 trainer=BT_UUID_INIT_16(0xfff6);
static atomic_t packets, bytes, valid, invalid, boot;
static struct k_spinlock sample_lock;
static uint16_t latest[8];
static uint8_t latest_wire[30];
static size_t latest_len;
static const struct device *wire_uart=DEVICE_DT_GET(ANCHOR_UART_NODE);
static uint8_t dma_frame[30];
static uint32_t generation, consumed;
static bool latest_is_pose;
static struct {
 uint8_t wire[sizeof(latest_wire)];
 size_t len;
 uint32_t generation;
 uint8_t tag;
} pending_pose;
static unsigned pose_slots = 2;
static atomic_t uart_enabled, uart_done, uart_abort, uart_error, uart_skipped;
static atomic_t at_baud;
static atomic_t pose_requested, pose_frames;
static atomic_t audio_frames, audio_errors, audio_gaps;
static atomic_t audio_short, audio_long, audio_bad_structure, audio_bad_checksum;
static atomic_t rx_switches, rx_stops, rx_restarts, rx_rsp_fail, rx_stop_reason;
static atomic_t short_boundaries, checksum_boundaries;

static uint32_t cue_clock_us(void)
{
 return (uint32_t)k_ticks_to_us_floor64(k_uptime_ticks());
}
struct audio_trace { uint16_t seq; uint32_t rx, decoded, ble; };
static struct audio_trace audio_trace[32];
static struct k_spinlock audio_trace_lock;
struct pose_trace { uint32_t rx, picked, uart, done, replaced; };
static struct pose_trace pose_trace[256];
static uint8_t latest_pose_tag;

static void cue_report(const char *command)
{
 if (!strcmp(command, "ACLK")) {
  printk("ACLK %u\n", cue_clock_us());
 } else if (!strcmp(command, "PTRACECLEAR")) {
  k_spinlock_key_t key = k_spin_lock(&sample_lock);
  memset(pose_trace, 0, sizeof(pose_trace));
  k_spin_unlock(&sample_lock, key);
  key = k_spin_lock(&audio_trace_lock);
  memset(audio_trace, 0, sizeof(audio_trace));
  k_spin_unlock(&audio_trace_lock, key);
  printk("PTRACECLEAR OK\n");
 } else if (!strcmp(command, "PTRACE")) {
  for (unsigned i = 1; i < ARRAY_SIZE(pose_trace); ++i) {
   k_spinlock_key_t key = k_spin_lock(&sample_lock);
   struct pose_trace item = pose_trace[i];
   k_spin_unlock(&sample_lock, key);
   if (item.rx) {
    printk("AP %u %u %u\n", i, item.rx, item.uart);
    printk("AX %u %u %u\n", i, item.picked, item.done);
    if (item.replaced) printk("AR %u %u\n", i, item.replaced - item.rx);
   }
  }
  printk("PTRACE END\n");
 } else {
  for (unsigned i = 0; i < ARRAY_SIZE(audio_trace); ++i) {
   k_spinlock_key_t key = k_spin_lock(&audio_trace_lock);
   struct audio_trace item = audio_trace[i];
   k_spin_unlock(&audio_trace_lock, key);
   if (item.decoded) printk("AA %u %u %u %u\n", item.seq, item.rx, item.decoded, item.ble);
  }
  printk("ATRACE END\n");
 }
}

enum { BENCH_BAUD = 1000000, AUDIO_PACKET_BYTES = 168, LC3_PACKET_BYTES = 125 };
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
#define BENCH_FAST_BAUD 4000000
#endif

static bool bench_wire_baud(unsigned baud)
{
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
 return baud == BENCH_BAUD || baud == BENCH_FAST_BAUD;
#else
 return baud == BENCH_BAUD;
#endif
}

static atomic_t audio_forward, audio_handle, audio_epoch, audio_discovery;
static struct bt_conn *audio_peer;
static atomic_t headphone_scan_until, headphone_targeted, headphone_found;
static struct k_spinlock headphone_lock;
static bt_addr_le_t headphone_address;
struct headphone_command {
 uint8_t action;
 bt_addr_le_t address;
};
K_MSGQ_DEFINE(headphone_commands, sizeof(struct headphone_command), 4, 1);

static bool headphone_scanning(void)
{
 uint32_t deadline = atomic_get(&headphone_scan_until);
 return deadline && (int32_t)(deadline - k_uptime_get_32()) > 0;
}
static atomic_t external_audio, audio_ready, audio_interval, audio_phy;
static atomic_t audio_tx_octets, audio_tx_time, audio_rx_octets, audio_rx_time;
static uint32_t audio_event_us = CONFIG_BT_CTLR_SDC_MAX_CONN_EVENT_LEN_DEFAULT;
static bool audio_event_override;
static int set_acl_event_length(uint32_t event_us)
{
 const uint16_t opcode = BT_OP(BT_OGF_VS, 0x0105); /* Nordic ACL event length */
 struct net_buf *cmd = bt_hci_cmd_alloc(K_MSEC(100));
 if (!cmd) return -ENOMEM;
 net_buf_add_le32(cmd, event_us);
 return bt_hci_cmd_send_sync(opcode, cmd, NULL);
}
static const uint8_t sink_service_uuid[] = {
 BT_UUID_128_ENCODE(0x8642b24a, 0xbe7c, 0x4ec0, 0xabc6, 0x065c43920003)
};
static struct bt_conn *audio_destination(void)
{
 if (!atomic_get(&external_audio)) return peer;
 return atomic_get(&audio_ready) ? audio_peer : NULL;
}
static atomic_t audio_forwarded, audio_queue_drops, audio_send_failures;
static atomic_t audio_queue_full, audio_queue_expired, audio_queue_link_changed;
enum {
 AUDIO_CUE_IN_FLIGHT = 3, AUDIO_LC3_IN_FLIGHT = 4,
 CUE_QUEUE_AGE_MS = 40, LC3_QUEUE_AGE_MS = 240
};
struct audio_write_slot {
 uintptr_t token;
 struct bt_conn *conn;
};
static struct audio_write_slot audio_writes[AUDIO_LC3_IN_FLIGHT];
static struct k_spinlock audio_writes_lock;
static atomic_t audio_completed, audio_high_water;
static unsigned audio_writes_pending;
static uintptr_t audio_next_token;
static struct bt_uuid_128 audio_uuid = BT_UUID_INIT_128(
    BT_UUID_128_ENCODE(0x8642b24a, 0xbe7c, 0x4ec0, 0xabc6, 0x065c43920002));
static struct bt_gatt_discover_params audio_discover;
struct audio_frame {
 uint8_t bytes[AUDIO_PACKET_BYTES];
 uint8_t size;
 uint32_t queued_ms;
 atomic_val_t epoch;
};
K_MSGQ_DEFINE(audio_frames_to_send, sizeof(struct audio_frame), 4, 4);
K_MSGQ_DEFINE(lc3_frames_to_send, sizeof(struct audio_frame), 32, 4);
static K_SEM_DEFINE(audio_frame_ready, 0, 1);

static bool is_lc3_frame(const struct audio_frame *frame)
{
 return frame->bytes[0] == 4 || frame->bytes[0] == 5;
}

static uint32_t queue_age_limit(const struct audio_frame *frame)
{
 return is_lc3_frame(frame) ? LC3_QUEUE_AGE_MS : CUE_QUEUE_AGE_MS;
}
static K_SEM_DEFINE(audio_write_ready, 0, 1);

static void count_audio_drop(atomic_t *cause)
{
 atomic_inc(cause);
 atomic_inc(&audio_queue_drops);
}

static uint8_t audio_discovered(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                               struct bt_gatt_discover_params *params)
{
 ARG_UNUSED(params);
 if (conn == audio_destination()) {
  if (attr) atomic_set(&audio_handle, bt_gatt_attr_value_handle(attr));
  else atomic_clear(&audio_discovery);
 }
 return BT_GATT_ITER_STOP;
}

static void poll_audio_discovery(struct bt_conn *conn, void *unused)
{
 ARG_UNUSED(unused);
 if (conn != audio_destination() || !atomic_get(&stream_ready) ||
     !bench_wire_baud(atomic_get(&at_baud)) || !atomic_cas(&audio_discovery, 0, 1)) return;
 audio_discover = (struct bt_gatt_discover_params){
  .uuid = &audio_uuid.uuid, .func = audio_discovered,
  .start_handle = 1, .end_handle = 0xffff, .type = BT_GATT_DISCOVER_CHARACTERISTIC,
 };
 if (bt_gatt_discover(conn, &audio_discover)) atomic_clear(&audio_discovery);
}

static struct bt_gatt_read_params audio_ready_read;
static atomic_t audio_status_pending, audio_status_confirmed, audio_status_epoch, audio_status_ms;
static atomic_val_t audio_request_epoch;

static uint8_t audio_ready_response(struct bt_conn *conn, uint8_t err,
                                   struct bt_gatt_read_params *params, const void *data,
                                   uint16_t len)
{
 ARG_UNUSED(params);
 if (audio_request_epoch == atomic_get(&audio_epoch) && conn == audio_destination()) {
  const uint8_t *status = data;
  bool ready = !err && len == 2 && status && status[0] == 1 && status[1] == 1;
  atomic_set(&audio_status_ms, k_uptime_get_32());
  atomic_set(&audio_status_epoch, audio_request_epoch);
  atomic_set(&audio_status_confirmed, ready);
 }
 atomic_clear(&audio_status_pending);
 return BT_GATT_ITER_STOP;
}

static void poll_audio_ready(struct bt_conn *conn, void *unused)
{
 ARG_UNUSED(unused);
 uint16_t handle = atomic_get(&audio_handle);
 if (!handle || !atomic_get(&external_audio) || !atomic_get(&audio_forward) ||
     !atomic_get(&stream_ready) || conn != audio_destination() ||
     !atomic_cas(&audio_status_pending, 0, 1))
  return;

 audio_request_epoch = atomic_get(&audio_epoch);
 audio_ready_read = (struct bt_gatt_read_params){
  .func = audio_ready_response, .handle_count = 1,
  .single = {.handle = handle, .offset = 0},
 };
 if (bt_gatt_read(conn, &audio_ready_read)) atomic_clear(&audio_status_pending);
}

static bool remote_audio_ready(void)
{
 return atomic_get(&external_audio) && atomic_get(&audio_forward) &&
        atomic_get(&audio_ready) && atomic_get(&audio_handle) &&
        atomic_get(&audio_status_confirmed) &&
        atomic_get(&audio_status_epoch) == atomic_get(&audio_epoch) &&
        k_uptime_get_32() - (uint32_t)atomic_get(&audio_status_ms) < 3000;
}

static void find_audio_peer(struct bt_conn *conn, void *out)
{
 if (conn == audio_destination() && atomic_get(&stream_ready))
  *(struct bt_conn **)out = bt_conn_ref(conn);
}

static uintptr_t reserve_audio_write(struct bt_conn *conn, const struct audio_frame *frame)
{
 const uint32_t age_limit = queue_age_limit(frame);
 while (true) {
  uint32_t age = k_uptime_get_32() - frame->queued_ms;
  if (age >= age_limit || frame->epoch != atomic_get(&audio_epoch) ||
      !atomic_get(&audio_forward) || !atomic_get(&stream_ready) ||
      conn != audio_destination()) return 0;

  k_spinlock_key_t key = k_spin_lock(&audio_writes_lock);
  unsigned limit = 1;
  if (atomic_get(&external_audio)) {
   limit = is_lc3_frame(frame) && !k_msgq_num_used_get(&audio_frames_to_send) ?
      AUDIO_LC3_IN_FLIGHT : AUDIO_CUE_IN_FLIGHT;
  }
  if (audio_writes_pending < limit && frame->epoch == atomic_get(&audio_epoch)) {
   for (size_t i = 0; i < ARRAY_SIZE(audio_writes); ++i) {
    if (audio_writes[i].token) continue;
    if (++audio_next_token == 0) ++audio_next_token;
    audio_writes[i] = (struct audio_write_slot){audio_next_token, conn};
    if (++audio_writes_pending > atomic_get(&audio_high_water)) {
     atomic_set(&audio_high_water, audio_writes_pending);
    }
    k_spin_unlock(&audio_writes_lock, key);
    return audio_next_token;
   }
  }
  k_spin_unlock(&audio_writes_lock, key);
  k_sem_take(&audio_write_ready, K_MSEC(MIN(age_limit - age, 8u)));
 }
}

/* Disconnect releases every slot for that link. Tokens prevent an old callback
 * from releasing a slot that was already reused after reconnecting. */
static bool release_audio_writes(struct bt_conn *conn, uintptr_t token)
{
 bool released = false;
 k_spinlock_key_t key = k_spin_lock(&audio_writes_lock);
 for (size_t i = 0; i < ARRAY_SIZE(audio_writes); ++i) {
  if (audio_writes[i].conn != conn || (token && audio_writes[i].token != token)) continue;
  audio_writes[i] = (struct audio_write_slot){0};
  --audio_writes_pending;
  released = true;
 }
 k_spin_unlock(&audio_writes_lock, key);
 if (released) k_sem_give(&audio_write_ready);
 return released;
}

static void audio_sent(struct bt_conn *conn, void *token)
{
 if (release_audio_writes(conn, (uintptr_t)token)) atomic_inc(&audio_completed);
}

static void audio_forward_thread(void *a, void *b, void *c)
{
 struct audio_frame frame;
 while (true) {
  if (k_msgq_get(&audio_frames_to_send, &frame, K_NO_WAIT) &&
      k_msgq_get(&lc3_frames_to_send, &frame, K_NO_WAIT)) {
   k_sem_take(&audio_frame_ready, K_FOREVER);
   continue;
  }
  const uint16_t handle = atomic_get(&audio_handle);
  if (!handle || frame.epoch != atomic_get(&audio_epoch)) {
   count_audio_drop(&audio_queue_link_changed);
   continue;
  }
  if (k_uptime_get_32() - frame.queued_ms >= queue_age_limit(&frame)) {
   count_audio_drop(&audio_queue_expired);
   continue;
  }

  struct bt_conn *conn = NULL;
  bt_conn_foreach(BT_CONN_TYPE_LE, find_audio_peer, &conn);
  if (!conn) {
   atomic_inc(&audio_send_failures);
   continue;
  }

  uint8_t value[AUDIO_PACKET_BYTES + 3];
  const uint16_t length = frame.size + 3;
  value[0] = frame.bytes[1];
  value[1] = frame.bytes[2];
  value[2] = 0;
  memcpy(value + 3, frame.bytes, frame.size);
  if (bt_gatt_get_mtu(conn) < length + 3) {
   atomic_inc(&audio_send_failures);
   bt_conn_unref(conn);
   continue;
  }
  uintptr_t token = reserve_audio_write(conn, &frame);
  if (!token) {
   bool expired = k_uptime_get_32() - frame.queued_ms >= queue_age_limit(&frame);
   count_audio_drop(expired ? &audio_queue_expired : &audio_queue_link_changed);
   bt_conn_unref(conn);
   continue;
  }
  if (frame.epoch != atomic_get(&audio_epoch) || !atomic_get(&audio_forward)) {
   release_audio_writes(conn, token);
   count_audio_drop(&audio_queue_link_changed);
   bt_conn_unref(conn);
   continue;
  }

  const uint32_t submitted = cue_clock_us();
  int error = bt_gatt_write_without_response_cb(conn, handle, value, length,
                                               false, audio_sent, (void *)token);
  if (error) {
   release_audio_writes(conn, token);
   atomic_inc(&audio_send_failures);
  } else {
   atomic_inc(&audio_forwarded);
   const uint16_t sequence = sys_get_le16(frame.bytes + 1);
   k_spinlock_key_t key = k_spin_lock(&audio_trace_lock);
   struct audio_trace *trace = &audio_trace[sequence % 32];
   if (trace->seq == sequence) trace->ble = submitted;
   k_spin_unlock(&audio_trace_lock, key);
  }
  bt_conn_unref(conn);
 }
}
K_THREAD_DEFINE(audio_tid, 2048, audio_forward_thread, NULL, NULL, NULL, 8, 0, 0);

static void audio_report(void)
{
 printk("AUDIOBLE enabled=%ld handle=%ld rx=%ld forwarded=%ld queue_drop=%ld send_fail=%ld external=%ld audio_interval=%ld audio_phy=%ld tx_octets=%ld tx_time_us=%ld rx_octets=%ld rx_time_us=%ld event_us=%u completed=%ld high_water=%ld queue_full=%ld queue_expired=%ld queue_link=%ld\n",
        (long)atomic_get(&audio_forward), (long)atomic_get(&audio_handle),
        (long)atomic_get(&audio_frames), (long)atomic_get(&audio_forwarded),
        (long)atomic_get(&audio_queue_drops), (long)atomic_get(&audio_send_failures),
        (long)atomic_get(&external_audio), (long)atomic_get(&audio_interval),
        (long)atomic_get(&audio_phy), (long)atomic_get(&audio_tx_octets),
        (long)atomic_get(&audio_tx_time), (long)atomic_get(&audio_rx_octets),
        (long)atomic_get(&audio_rx_time), audio_event_us,
        (long)atomic_get(&audio_completed), (long)atomic_get(&audio_high_water),
        (long)atomic_get(&audio_queue_full), (long)atomic_get(&audio_queue_expired),
        (long)atomic_get(&audio_queue_link_changed));
}
struct encoded_audio_frame {
 uint8_t bytes[AUDIO_PACKET_BYTES + 1];
 uint16_t size;
 uint16_t boundaries;
 uint32_t rx_us;
 atomic_val_t epoch;
};
K_MSGQ_DEFINE(encoded_audio_to_decode, sizeof(struct encoded_audio_frame), 8, 4);

static void finish_audio_packet(const struct encoded_audio_frame *encoded)
{
 struct audio_frame frame;
 uint8_t *packet = frame.bytes;
 if (encoded->size != AUDIO_PACKET_BYTES + 1 && encoded->size != LC3_PACKET_BYTES + 1 && encoded->size != 5 && encoded->size != 12) {
  atomic_inc(encoded->size < AUDIO_PACKET_BYTES + 1 ? &audio_short : &audio_long);
  if (encoded->boundaries) atomic_inc(&short_boundaries);
  atomic_inc(&audio_errors);
  return;
 }
 size_t read = 0, written = 0;
 while (read < encoded->size) {
  unsigned code = encoded->bytes[read++];
  unsigned count = code - 1;
  if (count > encoded->size - read || count > sizeof(frame.bytes) - written) goto invalid;
  memcpy(packet + written, encoded->bytes + read, count);
  written += count;
  read += count;
  if (code != 255 && read < encoded->size) {
   if (written == sizeof(frame.bytes)) goto invalid;
   packet[written++] = 0;
  }
 }
 const bool headphone_control = written >= 4 && packet[0] == 3 &&
  ((written == 4 && packet[1] >= 1 && packet[1] <= 3) ||
   (written == 11 && packet[1] == 4 && packet[2] <= BT_ADDR_LE_RANDOM));
 const bool lc3 = written == LC3_PACKET_BYTES && (packet[0] == 4 || packet[0] == 5);
 const bool adpcm = written == AUDIO_PACKET_BYTES && packet[0] == 2 && packet[5] <= 88;
 if (!headphone_control && !lc3 && !adpcm) goto invalid;
 unsigned first = 0, second = 0;
 for (size_t i = 0; i < written - 2; ++i) {
  first += packet[i];
  second += first;
 }
 if (first % 255 != packet[written - 2] || second % 255 != packet[written - 1]) {
  atomic_inc(&audio_bad_checksum);
  if (encoded->boundaries) atomic_inc(&checksum_boundaries);
  atomic_inc(&audio_errors);
  return;
 }
 if (headphone_control) {
  struct headphone_command command = {.action = packet[1]};
  if (command.action == 4) {
   command.address.type = packet[2];
   memcpy(command.address.a.val, packet + 3, sizeof(command.address.a.val));
  }
  k_msgq_put(&headphone_commands, &command, K_NO_WAIT);
  return;
 }

 uint16_t sequence = sys_get_le16(packet + 1);
 static uint16_t previous[2];
 static atomic_val_t previous_epoch[2];
 static bool have_sequence[2];
 if (have_sequence[lc3] && previous_epoch[lc3] == encoded->epoch)
  atomic_add(&audio_gaps, (uint16_t)(sequence - previous[lc3] - 1));
 have_sequence[lc3] = true;
 previous_epoch[lc3] = encoded->epoch;
 previous[lc3] = sequence;
 frame.size = written;
 atomic_inc(&audio_frames);
 k_spinlock_key_t key = k_spin_lock(&audio_trace_lock);
 audio_trace[sequence % 32] = (struct audio_trace){sequence, encoded->rx_us, cue_clock_us(), 0};
 k_spin_unlock(&audio_trace_lock, key);
 if (atomic_get(&audio_forward) && atomic_get(&audio_handle) && atomic_get(&stream_ready)) {
  frame.queued_ms = k_uptime_get_32();
  frame.epoch = encoded->epoch;
  struct k_msgq *queue = lc3 ? &lc3_frames_to_send : &audio_frames_to_send;
  if (k_msgq_put(queue, &frame, K_NO_WAIT)) count_audio_drop(&audio_queue_full);
  else k_sem_give(&audio_frame_ready);
 }
 return;
invalid:
 atomic_inc(&audio_bad_structure);
 atomic_inc(&audio_errors);
}

static void audio_decode_thread(void *a, void *b, void *c)
{
 struct encoded_audio_frame frame;
 while (true) {
  k_msgq_get(&encoded_audio_to_decode, &frame, K_FOREVER);
  if (frame.epoch == atomic_get(&audio_epoch)) finish_audio_packet(&frame);
 }
}
K_THREAD_DEFINE(audio_decoder_tid, 1536, audio_decode_thread, NULL, NULL, NULL, 7, 0, 0);

static struct {
 struct encoded_audio_frame frame;
 bool receiving;
 bool candidate;
 bool overflow;
} audio_rx;

static bool consume_audio_byte(uint8_t byte)
{
 if (!bench_wire_baud(atomic_get(&at_baud))) return false;
 if (byte == 0) {
  if (audio_rx.receiving && audio_rx.frame.size) {
   if (audio_rx.overflow) {
    atomic_inc(&audio_long);
    atomic_inc(&audio_errors);
   } else {
    audio_rx.frame.epoch = atomic_get(&audio_epoch);
    audio_rx.frame.rx_us = cue_clock_us();
    if (k_msgq_put(&encoded_audio_to_decode, &audio_rx.frame, K_NO_WAIT))
     atomic_inc(&audio_queue_drops);
   }
  }
  audio_rx.receiving = false;
  audio_rx.candidate = true;
  audio_rx.frame.size = 0;
  audio_rx.frame.boundaries = 0;
  audio_rx.overflow = false;
  return true;
 }
 if (audio_rx.candidate) {
  audio_rx.candidate = false;
  if (byte == 0xff) {
   audio_rx.receiving = true;
   return true;
  }
 }
 if (!audio_rx.receiving) return false;
 if (audio_rx.frame.size < sizeof(audio_rx.frame.bytes))
  audio_rx.frame.bytes[audio_rx.frame.size++] = byte;
 else
  audio_rx.overflow = true;
 return true;
}
static atomic_t diagnostic_tx, diagnostic_tx_ok, diagnostics_interval, diagnostics_phy;
static atomic_t diagnostics_reading, diagnostics_available, diagnostics_unsupported;
static struct k_spinlock diagnostics_lock;
static uint8_t yacht_diagnostics[16];
static struct bt_gatt_read_params diagnostics_read;
static struct bt_uuid_128 diagnostics_uuid = BT_UUID_INIT_128(
    BT_UUID_128_ENCODE(0x8642b24a, 0xbe7c, 0x4ec0, 0xabc6, 0x065c43920001));

static uint8_t uart_start_retries;
static bool update_authorized;
static uint8_t update_selector=0x59;
#if ANCHOR_NRF54
enum { WIRE_RX_BUF_BYTES = 1024, WIRE_RX_IDLE_US = 1500 };
#else
enum { WIRE_RX_BUF_BYTES = 128, WIRE_RX_IDLE_US = 10000 };
#endif
static uint8_t uart_rx_buf[WIRE_RX_BUF_BYTES], uart_rx_buf_pool[3][WIRE_RX_BUF_BYTES];
static bool rx_buf_busy[4];
K_MSGQ_DEFINE(at_q,sizeof(uint8_t),256,4);
static struct k_sem at_ready;
static char at_line[80];
static size_t at_line_len;
static K_SEM_DEFINE(frame_ready,0,1);
static K_SEM_DEFINE(tx_finished,0,1);
K_MUTEX_DEFINE(uart_tx_mutex);
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
static K_SEM_DEFINE(wire_rx_disabled, 0, 1);
static atomic_t wire_rx_reconfiguring;
#endif
static void wire_event(const struct device *dev,struct uart_event *evt,void *ctx){
 if(evt->type==UART_RX_BUF_REQUEST){
  int idx=-1;for(int i=0;i<4;i++)if(!rx_buf_busy[i]){idx=i;break;}
  if(idx>=0){uint8_t *b=idx==0?uart_rx_buf:uart_rx_buf_pool[idx-1];rx_buf_busy[idx]=true;int e=uart_rx_buf_rsp(dev,b,WIRE_RX_BUF_BYTES);if(e){rx_buf_busy[idx]=false;atomic_inc(&rx_rsp_fail);}if (e || !bench_wire_baud(atomic_get(&at_baud))) printk("UART RX_BUF_REQUEST idx=%d rsp=%d\n",idx,e);}
  else {atomic_inc(&rx_rsp_fail);printk("UART RX_BUF_REQUEST NO FREE BUFFER\n");}
 }else if(evt->type==UART_RX_RDY){
  for (size_t i = 0; i < evt->data.rx.len; ++i) {
   uint8_t c = evt->data.rx.buf[evt->data.rx.offset + i];
   if (consume_audio_byte(c)) continue;
   if (k_msgq_put(&at_q, &c, K_NO_WAIT)) {
    printk("AT RX queue full\n");
    continue;
   }
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
   if ((c == '\r' || c == '\n') && bench_wire_baud(atomic_get(&at_baud)) &&
       phone_monitor_requested()) {
    k_sem_give(&at_ready);
   }
#endif
  }
  if (!bench_wire_baud(atomic_get(&at_baud))) printk("AT RX bytes=%u\n",evt->data.rx.len);
 }else if(evt->type==UART_RX_BUF_RELEASED){
  if (bench_wire_baud(atomic_get(&at_baud))) {
   atomic_inc(&rx_switches);
   if (audio_rx.receiving) ++audio_rx.frame.boundaries;
  }
  for(int i=0;i<4;i++){uint8_t *b=i==0?uart_rx_buf:uart_rx_buf_pool[i-1];if(b==evt->data.rx_buf.buf)rx_buf_busy[i]=false;}
 }else if(evt->type==UART_RX_STOPPED){
  if (bench_wire_baud(atomic_get(&at_baud))) {
   atomic_inc(&rx_stops);
   atomic_or(&rx_stop_reason,evt->data.rx_stop.reason);
  } else {
   printk("UART RX_STOPPED reason=%u\n",evt->data.rx_stop.reason);
  }
 }else if(evt->type==UART_RX_DISABLED){
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
  if (atomic_get(&wire_rx_reconfiguring)) {
   k_sem_give(&wire_rx_disabled);
   return;
  }
#endif
  const bool streaming = bench_wire_baud(atomic_get(&at_baud));
  if (streaming) atomic_inc(&rx_restarts);
  else printk("UART RX_DISABLED\n");
  if (atomic_get(&uart_enabled)) {
   memset(rx_buf_busy, 0, sizeof(rx_buf_busy));
   rx_buf_busy[0] = true;
   int e = uart_rx_enable(dev, uart_rx_buf, sizeof(uart_rx_buf), WIRE_RX_IDLE_US);
   if (e || !streaming) printk("UART RX_RESTART=%d\n", e);
  }
 }else if(evt->type==UART_TX_DONE){
  if(!atomic_get(&diagnostic_tx))atomic_inc(&uart_done);
  else atomic_set(&diagnostic_tx_ok,1);
  k_sem_give(&tx_finished);
 }
 else if(evt->type==UART_TX_ABORTED){
  if(!atomic_get(&diagnostic_tx))atomic_inc(&uart_abort);
  k_sem_give(&tx_finished);
 }
}
/* Versioned, fixed-size records let existing TX15 parsers skip this type. */
static size_t encode_diagnostics(uint8_t kind, uint8_t *out)
{
 uint8_t data[14] = {0x91, 1, kind};
 uint32_t first, second;
 k_spinlock_key_t key;

 switch (kind) {
 case 0:
  first = TRAINER_BUILD_ID;
  second = atomic_get(&diagnostics_interval);
  data[11] = atomic_get(&diagnostics_phy);
  break;
 case 1:
  first = atomic_get(&valid);
  second = atomic_get(&uart_skipped);
  break;
 case 2:
  first = atomic_get(&uart_error);
  second = atomic_get(&uart_abort);
  break;
 case 3:
  key = k_spin_lock(&diagnostics_lock);
  first = sys_get_le32(yacht_diagnostics);
  second = sys_get_le24(yacht_diagnostics + 4);
  k_spin_unlock(&diagnostics_lock, key);
  break;
 case 4:
  key = k_spin_lock(&diagnostics_lock);
  first = sys_get_le24(yacht_diagnostics + 10);
  second = sys_get_le24(yacht_diagnostics + 13);
  k_spin_unlock(&diagnostics_lock, key);
  break;
 case 6:
  first = atomic_get(&audio_frames);
  second = atomic_get(&audio_errors);
  break;
 case 8: {
  bt_addr_le_t address = {0};
  k_spinlock_key_t audio_key = k_spin_lock(&headphone_lock);
  bool found = atomic_get(&headphone_found);
  if (found) bt_addr_le_copy(&address, &headphone_address);
  bool targeted = atomic_get(&headphone_targeted);
  k_spin_unlock(&headphone_lock, audio_key);
  first = sys_get_le32(address.a.val);
  second = sys_get_le16(address.a.val + 4) | ((uint32_t)address.type << 16);
  data[11] = 0xc0 | (targeted ? 0x10 : 0) |
             (headphone_scanning() ? 1 : 0) | (found ? 2 : 0) |
             (atomic_get(&external_audio) ? 4 : 0) | (atomic_get(&audio_ready) ? 8 : 0);
  break;
 }
 case 7:
  first = atomic_get(&pose_frames);
  second = atomic_get(&audio_gaps);
  /* Mark readiness support separately so older peers can be identified. */
  data[11] = 0x80 | remote_audio_ready();
  break;
 default:
  key = k_spin_lock(&diagnostics_lock);
  first = sys_get_le24(yacht_diagnostics + 7);
  k_spin_unlock(&diagnostics_lock, key);
  second = atomic_get(&invalid);
  break;
 }
 sys_put_le32(first, data + 3);
 sys_put_le32(second, data + 7);
 for (size_t i = 0; i < sizeof(data) - 1; ++i)
  data[13] ^= data[i];

 size_t n = 0;
 out[n++] = 0x7e;
 for (size_t i = 0; i < sizeof(data); ++i) {
  if (data[i] == 0x7e || data[i] == 0x7d) {
   out[n++] = 0x7d;
   out[n++] = data[i] ^ 0x20;
  } else {
   out[n++] = data[i];
  }
 }
 out[n++] = 0x7e;
 return n;
}

static void send_diagnostics_after_trainer(void)
{
 static uint32_t next_ms;
 static uint8_t kind;
 uint32_t now = k_uptime_get_32();

 unsigned baud = atomic_get(&at_baud);
 bool have_diagnostics = atomic_get(&diagnostics_available);
 if ((!have_diagnostics && !bench_wire_baud(baud)) || !atomic_get(&stream_ready) ||
     (int32_t)(now - next_ms) < 0 || baud < 115200)
  return;

 /* A queued trainer frame always wins. Only send in the gap after TX. */
 k_spinlock_key_t key = k_spin_lock(&sample_lock);
 bool trainer_pending = generation != consumed;
 k_spin_unlock(&sample_lock, key);
 if (trainer_pending)
  return;

 const unsigned count = bench_wire_baud(baud) ? 9 : 6;
 if (!have_diagnostics && (kind < 7 || kind >= count)) kind = 7;
 else if (kind >= count) kind = 0;
 size_t n = encode_diagnostics(kind, dma_frame);
 k_sem_reset(&tx_finished);
 atomic_set(&diagnostic_tx, 1);
 atomic_clear(&diagnostic_tx_ok);
 if (!uart_tx(wire_uart, dma_frame, n, SYS_FOREVER_US)) {
  k_sem_take(&tx_finished, K_FOREVER);
  if (atomic_get(&diagnostic_tx_ok))
   kind = (kind + 1) % count;
 }
 atomic_clear(&diagnostic_tx);
 next_ms = now + (have_diagnostics ? 165 : 1000);
}

/* Keep at most one extra pose when notifications arrive back to back.
 * If both slots are occupied, discard the oldest slot instead of building a backlog.
 */
static void enqueue_pose(const uint8_t *wire, size_t len, uint8_t tag)
{
 uint32_t now = cue_clock_us();
 k_spinlock_key_t key = k_spin_lock(&sample_lock);

 if (latest_is_pose && latest_len && generation != consumed) {
  uint8_t replaced = latest_pose_tag;
  if (pose_slots == 2) {
   replaced = pending_pose.len ? pending_pose.tag : 0;
   memcpy(pending_pose.wire, latest_wire, latest_len);
   pending_pose.len = latest_len;
   pending_pose.generation = generation;
   pending_pose.tag = latest_pose_tag;
  }
  if (replaced && pose_trace[replaced].rx)
   pose_trace[replaced].replaced = now;
 }
 memcpy(latest_wire, wire, len);
 latest_len = len;
 latest_is_pose = true;
 latest_pose_tag = tag;
 generation++;
 if (tag) pose_trace[tag] = (struct pose_trace){.rx = now};
 k_spin_unlock(&sample_lock, key);
}

static void wire_thread(void *a,void *b,void *c){
 while(1){
  k_sem_take(&frame_ready,K_FOREVER);
  if(!atomic_get(&uart_enabled)||!atomic_get(&stream_ready))continue;
  k_spinlock_key_t key=k_spin_lock(&sample_lock);
  size_t n = 0;
  uint32_t seq = generation;
  uint8_t tag = 0;
  if (pending_pose.len) {
   n = pending_pose.len;
   seq = pending_pose.generation;
   tag = pending_pose.tag;
   memcpy(dma_frame, pending_pose.wire, n);
   pending_pose.len = 0;
  } else if (latest_len && seq != consumed) {
   n = latest_len;
   tag = latest_pose_tag;
   memcpy(dma_frame, latest_wire, n);
  }
  uint32_t previous = consumed;
  if (n) {
   consumed = seq;
   if (tag && pose_trace[tag].rx) pose_trace[tag].picked = cue_clock_us();
  }
  bool more = generation != consumed && latest_len;
  k_spin_unlock(&sample_lock,key);
  if (!n) continue;
  if (more) k_sem_give(&frame_ready);
  if (previous && seq - previous > 1) atomic_add(&uart_skipped, seq - previous - 1);
  k_mutex_lock(&uart_tx_mutex,K_FOREVER);if(!atomic_get(&stream_ready)){k_mutex_unlock(&uart_tx_mutex);continue;}k_sem_reset(&tx_finished);
  if (tag) {
   key=k_spin_lock(&sample_lock);
   if (pose_trace[tag].rx && !pose_trace[tag].uart) pose_trace[tag].uart=cue_clock_us();
   k_spin_unlock(&sample_lock,key);
  }
  int e=uart_tx(wire_uart,dma_frame,n,SYS_FOREVER_US);
  if(e){atomic_inc(&uart_error);k_mutex_unlock(&uart_tx_mutex);continue;}
  k_sem_take(&tx_finished,K_FOREVER);
  if (tag) {
   key=k_spin_lock(&sample_lock);
   pose_trace[tag].done=cue_clock_us();
   k_spin_unlock(&sample_lock,key);
  }
  send_diagnostics_after_trainer();
  k_mutex_unlock(&uart_tx_mutex);
 }
}
enum {
 WIRE_PRIORITY = 5,
 POSE_DISPATCH_PRIORITY = K_PRIO_COOP(CONFIG_BT_RX_PRIO - 1),
};
static atomic_t fast_pose_dispatch;
K_THREAD_DEFINE(wire_tid,1024,wire_thread,NULL,NULL,NULL,WIRE_PRIORITY,0,0);
/* Re-arm RX with the idle timeout configured for the new baud. */
static int wire_reconfigure(const struct uart_config *config)
{
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
 if (atomic_get(&uart_enabled)) {
  k_sem_reset(&wire_rx_disabled);
  atomic_set(&wire_rx_reconfiguring, 1);
  int stop = uart_rx_disable(wire_uart);
  if (!stop) stop = k_sem_take(&wire_rx_disabled, K_MSEC(20));
  if (stop && stop != -EFAULT) {
   atomic_clear(&wire_rx_reconfiguring);
   return stop;
  }
  int err = uart_configure(wire_uart, config);
  if (!err) atomic_set(&at_baud, config->baudrate);
  memset(rx_buf_busy, 0, sizeof(rx_buf_busy));
  rx_buf_busy[0] = true;
  atomic_clear(&wire_rx_reconfiguring);
  int start = uart_rx_enable(wire_uart, uart_rx_buf, sizeof(uart_rx_buf), WIRE_RX_IDLE_US);
  if (start) atomic_clear(&uart_enabled);
  return err ? err : start;
 }
#endif
 return uart_configure(wire_uart, config);
}
static int wire_start(void){
 if(atomic_get(&uart_enabled))return 0;
 if(!device_is_ready(wire_uart)){printk("UART not ready\n");return -ENODEV;}
 struct uart_config cfg={.baudrate=57600,.parity=UART_CFG_PARITY_NONE,.stop_bits=UART_CFG_STOP_BITS_1,.data_bits=UART_CFG_DATA_BITS_8,.flow_ctrl=UART_CFG_FLOW_CTRL_NONE};
 int e=uart_configure(wire_uart,&cfg);
 if(!e)e=uart_callback_set(wire_uart,wire_event,NULL);
 if(!e){
  memset(rx_buf_busy,0,sizeof(rx_buf_busy));
  rx_buf_busy[0]=true;
  e=uart_rx_enable(wire_uart,uart_rx_buf,sizeof(uart_rx_buf),WIRE_RX_IDLE_US);
 }
 if(!e){
  atomic_set(&at_baud,57600);
  atomic_set(&uart_enabled,1);
 }else{
  memset(rx_buf_busy,0,sizeof(rx_buf_busy));
 }
 printk("UART_START result=%d baud=57600 enabled=%d\n",e,(int)atomic_get(&uart_enabled));
 return e;
}
static uint16_t end_handle;
static void scan(void);
static atomic_t central_active, link_pending, lost_pending, discovery_requested;
static char peer_mac[13], selected_mac[13], found_mac[13];
static int64_t scan_after, discovery_until, sleep_at, wake_until;
static unsigned en_transitions;
#if ANCHOR_NRF54
static bool host_enable_seen;
static uint32_t reset_cause;
#endif
#if !ANCHOR_NRF54
static unsigned sleep_attempts;
static int bt_disable_result=-ENODATA;
#endif
static const char *sleep_state="idle";
static void scan_work_fn(struct k_work *w){scan();}
static K_WORK_DELAYABLE_DEFINE(scan_work,scan_work_fn);
static bool start_requested, started, role_active;
static bt_addr_le_t anchor_identity;
static void serial_irq(const struct device *dev, void *ctx){
 uint8_t b[32]; if(!uart_irq_update(dev))return;
 while(uart_irq_rx_ready(dev)){int n=uart_fifo_read(dev,b,sizeof(b));if(n<=0)break;ring_buf_put(&rx,b,n);}
}
static void uart_reply(const char *s){
 if(!atomic_get(&uart_enabled))return;
 static uint8_t tx[96];size_t n=strlen(s);if(n>sizeof(tx)-2)return;
 k_mutex_lock(&uart_tx_mutex,K_FOREVER);memcpy(tx,s,n);tx[n++]='\r';tx[n++]='\n';
 k_sem_reset(&tx_finished);
 int e=uart_tx(wire_uart,tx,n,SYS_FOREVER_US);
 if(!e)k_sem_take(&tx_finished,K_FOREVER);
 k_mutex_unlock(&uart_tx_mutex);
}
static void mac_format(const bt_addr_le_t *addr,char out[13]){
 snprintf(out,13,"%02X%02X%02X%02X%02X%02X",addr->a.val[5],addr->a.val[4],addr->a.val[3],addr->a.val[2],addr->a.val[1],addr->a.val[0]);
}
static void address_reply(const char *prefix,const char *mac){
 char line[64];snprintf(line,sizeof(line),"%s%s",prefix,mac);uart_reply(line);
}
static void at_identity(const char *prefix){char mac[13];mac_format(&anchor_identity,mac);address_reply(prefix,mac);}
static void stop_link(void){
 atomic_clear(&central_active);atomic_clear(&stream_ready);atomic_clear(&link_state);
 atomic_clear(&link_pending);atomic_clear(&lost_pending);atomic_clear(&discovery_requested);
 k_work_cancel_delayable(&scan_work);
 if(started){
  bt_le_scan_stop();
  if(audio_peer)bt_conn_disconnect(audio_peer,BT_HCI_ERR_REMOTE_USER_TERM_CONN);
  if(peer)bt_conn_disconnect(peer,BT_HCI_ERR_REMOTE_USER_TERM_CONN);
 }
 k_spinlock_key_t key=k_spin_lock(&sample_lock);latest_len=0;pending_pose.len=0;k_spin_unlock(&sample_lock,key);
}
static int64_t baud_probe_deadline;
static unsigned caps_queries, caps_switches, caps_last_requested, caps_confirmed, caps_timeouts;
static int caps_switch_result;

static void reset_host(void){
 baud_probe_deadline=0;
 stop_link();role_active=false;update_authorized=false;update_selector=0x59;start_requested=false;
 at_line_len=0;k_msgq_purge(&at_q);k_msgq_purge(&headphone_commands);
 atomic_set(&at_baud,57600);
 unsigned int irq_key = irq_lock();
 memset(&audio_rx, 0, sizeof(audio_rx));
 irq_unlock(irq_key);
 struct uart_config cfg={.baudrate=57600,.parity=UART_CFG_PARITY_NONE,.stop_bits=UART_CFG_STOP_BITS_1,.data_bits=UART_CFG_DATA_BITS_8,.flow_ctrl=UART_CFG_FLOW_CTRL_NONE};
 k_mutex_lock(&uart_tx_mutex,K_FOREVER);
 int e=wire_reconfigure(&cfg);if(!e)atomic_set(&at_baud,57600);
 k_mutex_unlock(&uart_tx_mutex);printk("BT disabled; baud reset=%d\n",e);
}
static void at_command(const char *s){

#if defined(CONFIG_BOARD_XIAO_NRF54L15)
 if (!strncmp(s, "AT+RIO=", 7)) {
  phone_gps_receive(s + 7);
  return;
 }
 if (!strncmp(s, "AT+CUE=", 7)) {
  char *end;
  unsigned long id = strtoul(s + 7, &end, 10);
  if (end == s + 7 || *end || id < 1 || id > UINT8_MAX ||
      phone_cue_send((uint8_t)id)) {
   uart_reply("ERROR");
  } else {
   uart_reply("OK+CUE");
  }
  return;
 }
#endif
 printk("UART AT< %s\n",s);
 if(!strcmp(s,"AT")) {
  if (baud_probe_deadline) ++caps_confirmed;
  baud_probe_deadline=0;
  uart_reply("OK");
 } else if (!strcmp(s,"AT+CAPS?") && atomic_get(&at_baud)==57600) {
  ++caps_queries;
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
  uart_reply("OK+CAPS:1,BAUD4000000,BAUD1000000,BAUD115200");
#else
  uart_reply("OK+CAPS:1,BAUD1000000,BAUD115200");
#endif
 } else if (!strncmp(s,"AT+BAUD=",8) && atomic_get(&at_baud)==57600) {
  unsigned baud;
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
  if (!strcmp(s+8,"4000000")) baud=BENCH_FAST_BAUD;
  else
#endif
  if (!strcmp(s+8,"1000000")) baud=BENCH_BAUD;
  else if (!strcmp(s+8,"115200")) baud=115200;
  else {uart_reply("ERROR");return;}
  ++caps_switches;
  caps_last_requested=baud;
  char reply[32];
  snprintf(reply,sizeof(reply),"OK+BAUD:%u",baud);
  uart_reply(reply);
  k_sleep(K_MSEC(50));
  struct uart_config config;
  k_mutex_lock(&uart_tx_mutex,K_FOREVER);
  int err=uart_config_get(wire_uart,&config);
  if (!err) {
   config.baudrate=baud;
   err=wire_reconfigure(&config);
  }
  caps_switch_result=err;
  if (!err) {
   atomic_set(&at_baud,baud);
   baud_probe_deadline=k_uptime_get()+1500;
  }
  k_mutex_unlock(&uart_tx_mutex);
  printk("CAPS baud request=%u result=%d active=%ld\n",baud,err,(long)atomic_get(&at_baud));
 }
 else if(!strcmp(s,"TESTBAUD57600")){struct uart_config c={.baudrate=57600,.parity=UART_CFG_PARITY_NONE,.stop_bits=UART_CFG_STOP_BITS_1,.data_bits=UART_CFG_DATA_BITS_8,.flow_ctrl=UART_CFG_FLOW_CTRL_NONE};int e=wire_reconfigure(&c);atomic_set(&at_baud,e?115200:57600);printk("UART test baud=%ld result=%d\n",(long)atomic_get(&at_baud),e);}
 else if(!strcmp(s,"AT+BAUD4") || !strcmp(s,"AT+BAUD1M")){
  const uint32_t baud = !strcmp(s, "AT+BAUD1M") ? BENCH_BAUD : 115200;
  uart_reply("OK");k_sleep(K_MSEC(50));
  struct uart_config c={.baudrate=baud,.parity=UART_CFG_PARITY_NONE,.stop_bits=UART_CFG_STOP_BITS_1,.data_bits=UART_CFG_DATA_BITS_8,.flow_ctrl=UART_CFG_FLOW_CTRL_NONE};
  k_mutex_lock(&uart_tx_mutex,K_FOREVER);
  int e=wire_reconfigure(&c);
  if(!e)atomic_set(&at_baud,baud);
  k_mutex_unlock(&uart_tx_mutex);
  printk("UART baud request=%u result=%d active=%ld\n",baud,e,(long)atomic_get(&at_baud));
 }else if(!strncmp(s,"AT+NAME",7)){char line[64];snprintf(line,sizeof(line),"OK+Name:%.55s",s+7);uart_reply(line);}
 else if(!strncmp(s,"AT+TXPW",7)){char line[32];snprintf(line,sizeof(line),"OK+Txpw:%.23s",s+7);uart_reply(line);uart_reply(ANCHOR_NRF54 ? "OK+CAPS:1" :
   IS_ENABLED(CONFIG_ANCHOR_LEGACY_BLE_DFU) ?
  "OK+CAPS:1,UPDATE_UART,UPDATE_UART460800,UPDATE_NRF_BLE" :
  "OK+CAPS:1,UPDATE_UART,UPDATE_UART460800");at_identity("Central:");}
#if !ANCHOR_NRF54
 else if(!strcmp(s,"AT+UPDATE=UART")||!strcmp(s,"AT+UPDATE=UART,460800")){
  if(role_active){uart_reply("ERROR");return;}
  update_selector=!strcmp(s,"AT+UPDATE=UART,460800")?0x5A:0x59;
  update_authorized=true;
  uart_reply(update_selector==0x5A?"OK+UPDATE:UART,460800":"OK+UPDATE:UART");
 }
 else if(IS_ENABLED(CONFIG_ANCHOR_LEGACY_BLE_DFU) && !strcmp(s,"AT+UPDATE=NRFBLE")){
  if(role_active || bt_enable_read()!=0){uart_reply("ERROR");return;}
  bt_addr_le_t dfu_identity=anchor_identity;
  /* S140's unbonded Legacy DFU increments only the low address byte. */
  dfu_identity.a.val[0]++;
  char mac[13];mac_format(&dfu_identity,mac);
  address_reply("OK+UPDATE:NRFBLE,",mac);
  atomic_set(&update_led,1);leds_tick();
  k_sleep(K_MSEC(100));
  NRF_POWER->GPREGRET=0xA8;
  sys_reboot(SYS_REBOOT_COLD);
 }
 else if(!strcmp(s,"AT+DOWNLOAD")){if(!update_authorized){uart_reply("ERROR");return;}uart_reply("OK+DOWNLOAD");atomic_set(&update_led,1);leds_tick();k_sleep(K_MSEC(100));NRF_POWER->GPREGRET=update_selector;sys_reboot(SYS_REBOOT_COLD);}

#endif
 else if(!strcmp(s,"AT+ROLE1")){
  uart_reply("OK+Role:1");at_identity("Central:");role_active=true;
  atomic_set(&central_active,1);scan_after=k_uptime_get()+300;
  if(!started){int e=start_bluetooth();printk("AT BLE init=%d\n",e);if(!e)started=true;}
 }
 else if(!strcmp(s,"AT+ROLE0")){stop_link();uart_reply("OK+Role:0");at_identity("Peripheral:");role_active=true;}
 else if(!strcmp(s,"AT+DISC?")){
  uart_reply("OK+DISCS");if(peer_mac[0]&&atomic_get(&link_state)==2)address_reply("OK+DISC:",peer_mac);
  else {found_mac[0]=0;atomic_set(&discovery_requested,1);discovery_until=k_uptime_get()+3500;scan_after=k_uptime_get();}
 }
 else if(!strncmp(s,"AT+CON",6)){
  const char *mac=s+6;if(strlen(mac)!=12||strspn(mac,"0123456789ABCDEFabcdef")!=12){uart_reply("ERROR");return;}
  for(int i=0;i<12;i++) {
   selected_mac[i]=(mac[i]>='a'&&mac[i]<='f')?mac[i]-32:mac[i];
  }
  selected_mac[12]=0;
  uart_reply("OK+CONNA");atomic_clear(&discovery_requested);
  if(atomic_get(&link_state)==2&&!strcmp(peer_mac,selected_mac)){atomic_clear(&stream_ready);atomic_set(&link_pending,1);}
  else {if(peer)bt_conn_disconnect(peer,BT_HCI_ERR_REMOTE_USER_TERM_CONN);scan_after=k_uptime_get()+300;}
 }
 else if(!strcmp(s,"AT+CLEAR")){selected_mac[0]=0;stop_link();uart_reply("OK+CLEAR");}
 else uart_reply("ERROR");
}
static void uart_commands(void){
 uint8_t c;
 while(k_msgq_get(&at_q,&c,K_NO_WAIT)==0){
  if(c=='\r'||c=='\n'){
   if(at_line_len){at_line[at_line_len]=0;at_command(at_line);at_line_len=0;}
  }else if(c<0x20||c>0x7e){printk("AT RX discarded nonprintable=%02x\n",c);at_line_len=0;}
  else if(at_line_len<sizeof(at_line)-1)at_line[at_line_len++]=(char)c;
  else at_line_len=0;
 }
}
static void audio_uart_report(void)
{
 printk("AUDIOUART rx=%ld errors=%ld gaps=%ld short=%ld long=%ld structure=%ld crc=%ld short_switch=%ld crc_switch=%ld dma_release=%ld stopped=%ld restarted=%ld reason=%ld rsp_fail=%ld hwcount=%d\n",
  (long)atomic_get(&audio_frames), (long)atomic_get(&audio_errors),
  (long)atomic_get(&audio_gaps), (long)atomic_get(&audio_short),
  (long)atomic_get(&audio_long), (long)atomic_get(&audio_bad_structure),
  (long)atomic_get(&audio_bad_checksum), (long)atomic_get(&short_boundaries),
  (long)atomic_get(&checksum_boundaries), (long)atomic_get(&rx_switches),
  (long)atomic_get(&rx_stops), (long)atomic_get(&rx_restarts),
  (long)atomic_get(&rx_stop_reason), (long)atomic_get(&rx_rsp_fail),
  IS_ENABLED(CONFIG_UART_0_NRF_USE_TIMER));
}

static void set_audio_peer(bool enable)
{
 if (enable == (bool)atomic_get(&external_audio)) return;
 atomic_clear(&audio_forward);
 atomic_inc(&audio_epoch);
 atomic_clear(&audio_handle);
 atomic_clear(&audio_discovery);
 atomic_set(&external_audio, enable);
 if (!enable && audio_peer) bt_conn_disconnect(audio_peer, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
 if (!enable && peer && atomic_get(&stream_ready)) bt_le_scan_stop();
 if (enable) scan_after = k_uptime_get();
}

static void run_headphone_commands(void)
{
 struct headphone_command command;
 while (!k_msgq_get(&headphone_commands, &command, K_NO_WAIT)) {
  if (command.action == 1 && !atomic_get(&external_audio)) {
   k_spinlock_key_t key = k_spin_lock(&headphone_lock);
   atomic_clear(&headphone_found);
   atomic_set(&headphone_scan_until, k_uptime_get_32() + 8000);
   k_spin_unlock(&headphone_lock, key);
   scan_after = k_uptime_get();
  } else if (command.action == 4 || (command.action == 2 && atomic_get(&headphone_found))) {
   k_spinlock_key_t key = k_spin_lock(&headphone_lock);
   atomic_clear(&headphone_scan_until);
   if (command.action == 4) {
    bt_addr_le_copy(&headphone_address, &command.address);
    atomic_set(&headphone_found, 1);
   }
   atomic_set(&headphone_targeted, 1);
   k_spin_unlock(&headphone_lock, key);
   audio_event_us = 2200;
   set_audio_peer(true);
   atomic_set(&audio_forward, 1);
  } else if (command.action == 3) {
   atomic_clear(&headphone_scan_until);
   atomic_clear(&headphone_targeted);
   set_audio_peer(false);
   if (peer) bt_le_scan_stop();
  }
 }
 if (atomic_get(&headphone_scan_until) && !headphone_scanning()) {
  atomic_clear(&headphone_scan_until);
  if (peer && !atomic_get(&external_audio)) bt_le_scan_stop();
 }
}

#if ANCHOR_NRF54
static void commands(void)
{
 static char line[40];
 static size_t len;
 uint8_t ch;
 while (ring_buf_get(&rx, &ch, 1)) {
  if (ch != '\r' && ch != '\n') {
   if (len < sizeof(line) - 1) line[len++] = ch;
   continue;
  }
  if (!len) continue;
  line[len] = '\0';
  len = 0;
  if (!strcmp(line, "PING")) {
   printk("PONG ANCHOR " CONFIG_SOC " EN_D0=%d UART=%d baud=%ld wake=%u\n",
          bt_enable_read(), atomic_get(&uart_enabled) != 0,
          (long)atomic_get(&at_baud), !!(reset_cause & RESET_LOW_POWER_WAKE));
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
  } else if (!strcmp(line, "PHONE ON")) {
   printk("PHONE_ADVERTISE result=%d\n", phone_cue_advertise());
  } else if (!strcmp(line, "PHONE CUE")) {
   phone_cue_send(1);
  } else if (!strncmp(line, "PHONE CUE ", 10)) {
   char *end;
   unsigned long id = strtoul(line + 10, &end, 10);
   if (end != line + 10 && !*end && id >= 1 && id <= UINT8_MAX) {
    phone_cue_send((uint8_t)id);
   }
  } else if (!strcmp(line, "WIREBAUD 4000000") || !strcmp(line, "WIREBAUD 1000000")) {
   const unsigned baud = line[9] == '4' ? BENCH_FAST_BAUD : BENCH_BAUD;
   struct uart_config config;
   k_mutex_lock(&uart_tx_mutex, K_FOREVER);
   int err = uart_config_get(wire_uart, &config);
   if (!err) {
    config.baudrate = baud;
    err = wire_reconfigure(&config);
   }
   if (!err) atomic_set(&at_baud, baud);
   k_mutex_unlock(&uart_tx_mutex);
   printk("WIREBAUD request=%u result=%d active=%ld\n", baud, err, (long)atomic_get(&at_baud));
#endif
  } else if (!strcmp(line, "CAPSSTATUS")) {
   printk("CAPSSTATUS queries=%u switches=%u requested=%u result=%d confirmed=%u timeouts=%u baud=%ld\n",
          caps_queries,caps_switches,caps_last_requested,caps_switch_result,
          caps_confirmed,caps_timeouts,(long)atomic_get(&at_baud));
  } else if (!strcmp(line, "ACLK") || !strcmp(line, "ATRACE") ||
             !strcmp(line, "PTRACE") || !strcmp(line, "PTRACECLEAR")) {
   cue_report(line);
  } else if (!strcmp(line, "AUDIOBLE?")) {
   audio_report();
  } else if (!strcmp(line, "AUDIOUART?")) {
   audio_uart_report();
  } else if (!strncmp(line, "BT_START ", 9) &&
             strlen(line + 9) == 12 &&
             strspn(line + 9, "0123456789ABCDEF") == 12) {
   memcpy(selected_mac, line + 9, sizeof(selected_mac));
   role_active = true;
   atomic_set(&central_active, 1);
   if (started) scan_after = k_uptime_get();
   else start_requested = true;
  } else if (!strcmp(line, "BT_STOP")) {
   stop_link();
   role_active = false;
   start_requested = false;
  }
 }
}
#else
static void sleep_report(void){
 uint32_t dtr=0;int rc=uart_line_ctrl_get(console,UART_LINE_CTRL_DTR,&dtr);
 int64_t remaining=sleep_at-k_uptime_get();
 printk("SLEEP EN_RAW=%d EN_TRANSITIONS=%u PIN_CNF=%08x GPIO_IN=%08x LATCH=%08x USBREGSTATUS=%08x DTR=%u DTR_RC=%d\n",bt_enable_read(),en_transitions,(unsigned)NRF_P0->PIN_CNF[2],(unsigned)NRF_P0->IN,(unsigned)NRF_P0->LATCH,(unsigned)NRF_POWER->USBREGSTATUS,(unsigned)dtr,rc);
 printk("SLEEP STATE=%s REMAINING_MS=%d ATTEMPTS=%u BT_DISABLE_RC=%d PEER=%d ROLE=%d DFU_AUTH=%d STARTED=%d RESETREAS=%08x OFF_WAKE=%d RETAINED=%02x\n",sleep_state,(int)(sleep_at&&remaining>0?remaining:0),sleep_attempts,bt_disable_result,peer!=NULL,role_active,update_authorized,started,(unsigned)startup_reset,!!(startup_reset&POWER_RESETREAS_OFF_Msk),(unsigned)startup_gp2);
}
static void commands(void){
 static char b[48];static unsigned n;uint8_t c;
 while(ring_buf_get(&rx,&c,1)){
 if(c==10||c==13){if(n){b[n]=0;if(!strcmp(b,"UART_DFU")||!strcmp(b,"AT+DOWNLOAD")){printk("UART DFU reboot\n");k_sleep(K_MSEC(100));NRF_POWER->GPREGRET=0x59;sys_reboot(SYS_REBOOT_COLD);}else if(!strcmp(b,"UF2")){printk("UF2 reboot\n");k_sleep(K_MSEC(100));NRF_POWER->GPREGRET=0x57;sys_reboot(SYS_REBOOT_COLD);}else if(!strcmp(b,"TESTBAUD57600")){if(atomic_get(&uart_enabled)){struct uart_config c={.baudrate=57600,.parity=UART_CFG_PARITY_NONE,.stop_bits=UART_CFG_STOP_BITS_1,.data_bits=UART_CFG_DATA_BITS_8,.flow_ctrl=UART_CFG_FLOW_CTRL_NONE};int e=wire_reconfigure(&c);atomic_set(&at_baud,e?115200:57600);printk("UART test baud=%ld result=%d\n",(long)atomic_get(&at_baud),e);}}else if(!strcmp(b,"UART_START")){uart_start_retries=5;wire_start();}
 else if(!strcmp(b,"VCC_LOW")){int e=vcc_set(0);printk("VCC P0.13=LOW (VCC OFF) result=%d readback=%d\\n",e,vcc_level());}
 else if(!strcmp(b,"VCC_HIGH")){int e=vcc_set(1);printk("VCC P0.13=HIGH (VCC ON) result=%d readback=%d\\n",e,vcc_level());}else if(!strcmp(b,"BT_START")){role_active=true;start_requested=true;}else if(!strncmp(b,"AUDIOEVENT ",11)){
 char *end;
 unsigned long value = strtoul(b+11,&end,10);
 if (!*end && value >= 750 && value <= 3000 && !audio_peer && !atomic_get(&external_audio)) {
  audio_event_us = value;
  printk("AUDIOEVENT %u\n", audio_event_us);
 } else printk("AUDIOEVENT INVALID\n");
 }

 else if(!strcmp(b,"AUDIOPEER ON") || !strcmp(b,"AUDIOPEER OFF")){
  atomic_clear(&headphone_targeted);
  atomic_clear(&headphone_scan_until);
  set_audio_peer(!strcmp(b,"AUDIOPEER ON"));
  audio_report();
 }else if(!strcmp(b,"AUDIOBLE ON") || !strcmp(b,"AUDIOBLE OFF")){
 bool enable = !strcmp(b,"AUDIOBLE ON");
 atomic_set(&audio_forward, enable);
 if (!enable) atomic_inc(&audio_epoch);
 audio_report();
 }else if(!strcmp(b,"POSEDISPATCH 0") || !strcmp(b,"POSEDISPATCH 1") || !strcmp(b,"POSEDISPATCH?")){
  if (strcmp(b, "POSEDISPATCH?")) {
   bool fast = !strcmp(b, "POSEDISPATCH 1");
   atomic_set(&fast_pose_dispatch, fast);
   k_thread_priority_set(wire_tid, fast ? POSE_DISPATCH_PRIORITY : WIRE_PRIORITY);
  }
  printk("POSEDISPATCH %ld\n", (long)atomic_get(&fast_pose_dispatch));
 }else if(!strcmp(b,"POSESLOTS 1") || !strcmp(b,"POSESLOTS 2") || !strcmp(b,"POSESLOTS?")){
  k_spinlock_key_t key = k_spin_lock(&sample_lock);
  if (b[10] == '1' || b[10] == '2') {
   pose_slots = b[10] - '0';
   if (pose_slots == 1) pending_pose.len = 0;
  }
  unsigned slots = pose_slots;
  k_spin_unlock(&sample_lock, key);
  printk("POSESLOTS %u\n", slots);
 }else if(!strcmp(b,"ACLK")||!strcmp(b,"PTRACE")||!strcmp(b,"PTRACECLEAR")||!strcmp(b,"ATRACE")){
 cue_report(b);
 }else if(!strcmp(b,"AUDIOBLE?")){audio_report();}else if(!strcmp(b,"AUDIOUART?")){audio_uart_report();}else if(!strcmp(b,"SLEEP?")){sleep_report();}else if(!strcmp(b,"PING")){int en=bt_enable_read();int vcc=vcc_level();printk("PONG ANCHOR GPREGRET=%02x GPREGRET2=%02x START=%02x/%02x MARK=%08x BT_EN_P0.02=%s(%d) VCC_EN_P0.13=%s(%d) RESET=%08x LED=%d\n",(unsigned)NRF_POWER->GPREGRET,(unsigned)NRF_POWER->GPREGRET2,(unsigned)startup_gp,(unsigned)startup_gp2,IS_ENABLED(CONFIG_BOARD_XIAO_BLE)?0U:(unsigned)(*((volatile uint32_t*)0x20007F78)),en>0?"HIGH":en==0?"LOW":"ERROR",en,vcc>0?"HIGH":vcc==0?"LOW":"ERROR",vcc,(unsigned)startup_reset,heartbeat_result);}n=0;}}
 else if(n<sizeof(b)-1)b[n++]=c;else n=0;
 }}
#endif

static uint8_t receive_yacht_diagnostics(struct bt_conn *conn, uint8_t err,
                                        struct bt_gatt_read_params *params,
                                        const void *data, uint16_t len)
{
 ARG_UNUSED(params);
 if (conn == peer) {
  if (!err && data && len == sizeof(yacht_diagnostics)) {
   k_spinlock_key_t key = k_spin_lock(&diagnostics_lock);
   memcpy(yacht_diagnostics, data, len);
   k_spin_unlock(&diagnostics_lock, key);
   atomic_set(&diagnostics_available, 1);
  } else {
   atomic_clear(&diagnostics_available);
   if (err == BT_ATT_ERR_ATTRIBUTE_NOT_FOUND || (!err && !data))
    atomic_set(&diagnostics_unsupported, 1);
  }
 }
 atomic_clear(&diagnostics_reading);
 return BT_GATT_ITER_STOP;
}

static void poll_yacht_diagnostics(struct bt_conn *conn, void *context)
{
 ARG_UNUSED(context);
 if (conn != peer || !atomic_get(&stream_ready) || atomic_get(&diagnostics_unsupported) ||
     !atomic_cas(&diagnostics_reading, 0, 1))
  return;

 diagnostics_read = (struct bt_gatt_read_params) {
  .func = receive_yacht_diagnostics, .handle_count = 0,
  .by_uuid = { .start_handle = 1, .end_handle = 0xffff, .uuid = &diagnostics_uuid.uuid },
 };
 if (bt_gatt_read(conn, &diagnostics_read))
  atomic_clear(&diagnostics_reading);
}

static bool valid_pose(const uint8_t *data, size_t len)
{
 if (len != 14 || data[0] != 0x92 || data[1] != 1) return false;
 uint8_t check = 0;
 for (size_t i = 0; i < len; ++i) check ^= data[i];
 if (check) return false;
 for (unsigned i = 0; i < 3; ++i) {
  int16_t angle = (int16_t)sys_get_le16(data + 2 + 2 * i);
  if (angle < -18000 || angle > 18000) return false;
 }
 return true;
}

static uint8_t notify(struct bt_conn *c,struct bt_gatt_subscribe_params *p,const void *data,uint16_t len){
 if(!data)return BT_GATT_ITER_STOP;
 if(!atomic_get(&central_active))return BT_GATT_ITER_CONTINUE;
 atomic_inc(&packets);atomic_add(&bytes,len);
 const uint8_t *b=data;uint16_t ch[8];
 if(len==2&&b[0]==13&&b[1]==10)atomic_inc(&boot);
 else if (bench_wire_baud(atomic_get(&at_baud)) && valid_pose(b, len)) {
  uint8_t wire[30];
  size_t n = 0;
  wire[n++] = 0x7e;
  for (size_t i = 0; i < len; ++i) {
   uint8_t byte = b[i];
   if (byte == 0x7d || byte == 0x7e) {
    wire[n++] = 0x7d;
    byte ^= 0x20;
   }
   wire[n++] = byte;
  }
  wire[n++] = 0x7e;
  enqueue_pose(wire, n, b[8]);
  atomic_inc(&valid);
  atomic_inc(&pose_frames);
  k_sem_give(&frame_ready);
  /* Let the UART worker start DMA before processing the next notification. */
  if (atomic_get(&fast_pose_dispatch)) k_yield();
 } else if(trainer_decode(b,len,ch)){
  if (bench_wire_baud(atomic_get(&at_baud)) && atomic_cas(&pose_requested, 0, 1)) {
   int error = bt_gatt_write_without_response(c, p->value_handle, "YPS1", 4, false);
   if (error) atomic_clear(&pose_requested);
  }
  k_spinlock_key_t key=k_spin_lock(&sample_lock);
  latest_pose_tag=0;
  latest_is_pose=false;
  pending_pose.len=0;
  memcpy(latest,ch,sizeof(latest));memcpy(latest_wire,b,len);latest_len=len;generation++;
  k_spin_unlock(&sample_lock,key);atomic_inc(&valid);k_sem_give(&frame_ready);
 }else atomic_inc(&invalid);
 return BT_GATT_ITER_CONTINUE;
}
static uint8_t discover(struct bt_conn *c,const struct bt_gatt_attr *a,struct bt_gatt_discover_params *p){
 if(!a){printk("Discovery failed stage=%u\n",p->type);bt_conn_disconnect(c,BT_HCI_ERR_REMOTE_USER_TERM_CONN);return BT_GATT_ITER_STOP;}
 int err;
 if(p->type==BT_GATT_DISCOVER_PRIMARY){
 struct bt_gatt_service_val *v=a->user_data;char u[40];bt_uuid_to_str(v->uuid,u,sizeof(u));printk("SERVICE %s handles=%u-%u\n",u,a->handle,v->end_handle);if(bt_uuid_cmp(v->uuid,&service.uuid))return BT_GATT_ITER_CONTINUE;end_handle=v->end_handle;
 p->uuid=NULL;p->start_handle=a->handle+1;p->end_handle=end_handle;p->type=BT_GATT_DISCOVER_CHARACTERISTIC;
 err=bt_gatt_discover(c,p);
 }else if(p->type==BT_GATT_DISCOVER_CHARACTERISTIC){
 struct bt_gatt_chrc *v=a->user_data;char u[40];bt_uuid_to_str(v->uuid,u,sizeof(u));printk("CHAR %s handle=%u value=%u props=%u\n",u,a->handle,v->value_handle,v->properties);if(bt_uuid_cmp(v->uuid,&trainer.uuid))return BT_GATT_ITER_CONTINUE;sub.value_handle=bt_gatt_attr_value_handle(a);p->uuid=BT_UUID_GATT_CCC;p->start_handle=sub.value_handle+1;p->type=BT_GATT_DISCOVER_DESCRIPTOR;
 err=bt_gatt_discover(c,p);
 }else{
 sub.ccc_handle=a->handle;sub.notify=notify;sub.value=BT_GATT_CCC_NOTIFY;
 err=bt_gatt_subscribe(c,&sub);if(!err&&atomic_get(&central_active)){atomic_set(&link_state,2);atomic_set(&link_pending,1);}printk("Subscribe result=%d value=%u ccc=%u\n",err,sub.value_handle,sub.ccc_handle);
 }
 if(err){printk("GATT error=%d\n",err);bt_conn_disconnect(c,BT_HCI_ERR_REMOTE_USER_TERM_CONN);}
 return BT_GATT_ITER_STOP;
}
#if defined(CONFIG_BT_USER_DATA_LEN_UPDATE)
static void audio_data_len(struct bt_conn *c, struct bt_conn_le_data_len_info *info)
{
 if (c != audio_peer) return;
 atomic_set(&audio_tx_octets, info->tx_max_len);
 atomic_set(&audio_tx_time, info->tx_max_time);
 atomic_set(&audio_rx_octets, info->rx_max_len);
 atomic_set(&audio_rx_time, info->rx_max_time);
}

#endif

static void connected(struct bt_conn *c,uint8_t err){
 if (c == audio_peer) {
  if (audio_event_override) {
   audio_event_override = false;
   set_acl_event_length(CONFIG_BT_CTLR_SDC_MAX_CONN_EVENT_LEN_DEFAULT);
  }
  if (err) {
   bt_conn_unref(audio_peer);
   audio_peer = NULL;
   k_work_reschedule(&scan_work, K_SECONDS(1));
   return;
  }
  if (!atomic_get(&external_audio) || !atomic_get(&central_active)) {
   bt_conn_disconnect(c, BT_HCI_ERR_REMOTE_USER_TERM_CONN);
   return;
  }
  struct bt_conn_info info;
  if (!bt_conn_get_info(c, &info)) {
   atomic_set(&audio_interval, info.le.interval_us);
#if defined(CONFIG_BT_USER_DATA_LEN_UPDATE)
   if (info.le.data_len) {
    struct bt_conn_le_data_len_info lengths = *info.le.data_len;
    audio_data_len(c, &lengths);
   }
#endif
  }
  atomic_set(&audio_phy, BT_GAP_LE_PHY_1M);
  atomic_set(&audio_ready, 1);
  bt_conn_le_phy_update(c, BT_CONN_LE_PHY_PARAM_2M);
  return;
 }
 if (c != peer) return;
 if(err){printk("Connection failed=%u\n",err);bt_conn_unref(peer);peer=NULL;k_work_reschedule(&scan_work,K_SECONDS(1));return;}
 if(!atomic_get(&central_active)){bt_conn_disconnect(c,BT_HCI_ERR_REMOTE_USER_TERM_CONN);return;}
 mac_format(bt_conn_get_dst(c),peer_mac);
 printk("Connected BLE\n");
 struct bt_conn_info i;
 atomic_clear(&diagnostics_available);
 atomic_clear(&diagnostics_unsupported);
 atomic_set(&diagnostics_phy, BT_GAP_LE_PHY_1M);
 atomic_clear(&diagnostics_interval);
 if(!bt_conn_get_info(c,&i)){
  atomic_set(&diagnostics_interval, i.le.interval_us);
  printk("interval_us=%u latency=%u\n",i.le.interval_us,i.le.latency);
 }
 
 memset(&disc,0,sizeof(disc));memset(&sub,0,sizeof(sub));
 disc.uuid=NULL;disc.func=discover;disc.start_handle=1;disc.end_handle=0xffff;disc.type=BT_GATT_DISCOVER_PRIMARY;
 int e=bt_gatt_discover(c,&disc);if(e)bt_conn_disconnect(c,BT_HCI_ERR_REMOTE_USER_TERM_CONN);
}
static void disconnected(struct bt_conn *c,uint8_t reason){
 release_audio_writes(c, 0);
 if (c == audio_peer) {
  atomic_clear(&audio_ready);
  bt_conn_unref(audio_peer);
  audio_peer = NULL;
  atomic_clear(&audio_interval);
  atomic_clear(&audio_phy);
  if (atomic_get(&external_audio)) {
   atomic_inc(&audio_epoch);
   atomic_clear(&audio_handle);
   atomic_clear(&audio_discovery);
   k_work_reschedule(&scan_work, K_SECONDS(1));
  }
  return;
 }
 if (c != peer) return;
 atomic_inc(&audio_epoch);
 if (!atomic_get(&external_audio)) {
  atomic_clear(&audio_handle);
  atomic_clear(&audio_discovery);
 }
 atomic_clear(&pose_requested);atomic_clear(&diagnostics_available);printk("Disconnected reason=%u\n",reason);k_spinlock_key_t key=k_spin_lock(&sample_lock);latest_len=0;pending_pose.len=0;memset(latest,0,sizeof(latest));k_spin_unlock(&sample_lock,key);if(peer){bt_conn_unref(peer);peer=NULL;}if(atomic_get(&stream_ready))atomic_set(&lost_pending,1);atomic_clear(&stream_ready);atomic_clear(&link_pending);atomic_clear(&link_state);if(atomic_get(&central_active))k_work_reschedule(&scan_work,K_SECONDS(1));}
static void phy(struct bt_conn *c,struct bt_conn_le_phy_info *p){
 if (c == audio_peer) {
  atomic_set(&audio_phy, p->rx_phy);
  return;
 }
 if (c != peer) return;
 atomic_set(&diagnostics_phy, p->rx_phy);
 printk("PHY tx=%u rx=%u\n",p->tx_phy,p->rx_phy);
}
static void diagnostics_params_updated(struct bt_conn *c,uint16_t interval,uint16_t latency,uint16_t timeout)
{
 ARG_UNUSED(latency);
 ARG_UNUSED(timeout);
 if (c == audio_peer) atomic_set(&audio_interval, (uint32_t)interval * 1250);
 else if (c == peer) atomic_set(&diagnostics_interval, (uint32_t)interval * 1250);
}
#if defined(CONFIG_BT_SHORTER_CONNECTION_INTERVALS)
static void conn_rate_changed(struct bt_conn *conn, uint8_t status,
                              const struct bt_conn_le_conn_rate_changed *params)
{
 if (conn == audio_peer) {
  if (!status) atomic_set(&audio_interval, params->interval_us);
  return;
 }
 if (conn != peer) return;
 if (status) {
  printk("SCI status=%u\n", status);
  return;
 }
 atomic_set(&diagnostics_interval, params->interval_us);
 printk("SCI interval_us=%u latency=%u subrate=%u\n",
        params->interval_us, params->peripheral_latency, params->subrate_factor);
}
#endif
BT_CONN_CB_DEFINE(callbacks)={
 .connected=connected,.disconnected=disconnected,.le_phy_updated=phy,
 .le_param_updated=diagnostics_params_updated,
#if defined(CONFIG_BT_USER_DATA_LEN_UPDATE)
 .le_data_len_updated=audio_data_len,
#endif
#if defined(CONFIG_BT_SHORTER_CONNECTION_INTERVALS)
 .conn_rate_changed=conn_rate_changed,
#endif
};
static bool match(struct bt_data *d,void *u){
 if(d->type==BT_DATA_UUID16_ALL||d->type==BT_DATA_UUID16_SOME){
  for(int i=0;i+1<d->data_len;i+=2){
   if(d->data[i]==0xf0&&d->data[i+1]==0xff){
    *(bool*)u=true;
    return false;
   }
  }
 }
 return true;
}
static bool match_sink(struct bt_data *data, void *out)
{
 if (data->type == BT_DATA_UUID128_ALL || data->type == BT_DATA_UUID128_SOME) {
  for (size_t offset = 0; offset + sizeof(sink_service_uuid) <= data->data_len;
       offset += sizeof(sink_service_uuid)) {
   if (!memcmp(data->data + offset, sink_service_uuid, sizeof(sink_service_uuid))) {
    *(bool *)out = true;
    return false;
   }
  }
 }
 return true;
}

static bool need_audio_peer(void)
{
 return (atomic_get(&external_audio) || headphone_scanning()) && atomic_get(&stream_ready) &&
        bench_wire_baud(atomic_get(&at_baud)) && !audio_peer;
}

static void found(const bt_addr_le_t *addr,int8_t rssi,uint8_t type,struct net_buf_simple *ad){
 if(!atomic_get(&central_active))return;
 if (peer) {
  bool is_sink = false;
  if (!need_audio_peer()) return;
  bt_data_parse(ad, match_sink, &is_sink);
  if (!is_sink) return;
  k_spinlock_key_t key = k_spin_lock(&headphone_lock);
  if (headphone_scanning()) {
   bt_addr_le_copy(&headphone_address, addr);
   atomic_set(&headphone_found, 1);
  }
  bool selected = !atomic_get(&headphone_targeted) ||
                  !bt_addr_le_cmp(addr, &headphone_address);
  k_spin_unlock(&headphone_lock, key);
  if (!atomic_get(&external_audio) || !selected) return;
  bt_le_scan_stop();
  if (audio_event_us != CONFIG_BT_CTLR_SDC_MAX_CONN_EVENT_LEN_DEFAULT) {
   int rc = set_acl_event_length(audio_event_us);
   if (rc) {
    printk("Audio event length error=%d\n", rc);
    k_work_reschedule(&scan_work,K_SECONDS(1));
    return;
   }
   audio_event_override = true;
  }
  int err = bt_conn_le_create(addr, BT_CONN_LE_CREATE_CONN,
                              BT_LE_CONN_PARAM(6, 6, 0, 400), &audio_peer);
  printk("Audio peer create=%d RSSI=%d\n", err, rssi);
  if (err) {
   if (audio_event_override) {
    audio_event_override = false;
    set_acl_event_length(CONFIG_BT_CTLR_SDC_MAX_CONN_EVENT_LEN_DEFAULT);
   }
   k_work_reschedule(&scan_work, K_SECONDS(1));
  }
  return;
 }
 bool yes=false;
 bt_data_parse(ad,match,&yes);
 if(!yes)return;
 char mac[13];mac_format(addr,mac);
 if(atomic_get(&discovery_requested)){memcpy(found_mac,mac,13);return;}
 if(selected_mac[0]&&strcmp(selected_mac,mac))return;
 bt_le_scan_stop();
 int e=bt_conn_le_create(addr,BT_CONN_LE_CREATE_CONN,BT_LE_CONN_PARAM(6,6,0,400),&peer);
 printk("Create result=%d RSSI=%d\n",e,rssi);
 if(e)k_work_reschedule(&scan_work,K_SECONDS(1));else atomic_set(&link_state,3);
}
static void scan(void){
 if(!started||!atomic_get(&central_active)||(peer&&!need_audio_peer()))return;
 int e=bt_le_scan_start(peer ? BT_LE_SCAN_PASSIVE : BT_LE_SCAN_ACTIVE,found);
 if(!peer&&(!e||e==-EALREADY))atomic_set(&link_state,1);
 if (peer && e == -EALREADY) return;
 printk("Scan result=%d\n",e);
}
#if ANCHOR_NRF54
static void sleep_until_host_enabled(void)
{
 if (started) {
  int err=bt_disable();
  if (err) {
   printk("System OFF BLE shutdown failed=%d\n",err);
   sleep_at=k_uptime_get()+2500;
   return;
  }
  started=false;
 }

 int err=gpio_pin_interrupt_configure(enable_gpio,ANCHOR_ENABLE_PIN,GPIO_INT_LEVEL_LOW);
 if (err) {
  printk("System OFF wake pin setup failed=%d\n",err);
  sleep_at=0;
  atomic_clear(&sleep_pending);
  return;
 }
 if (bt_enable_read()!=1) {
  gpio_pin_interrupt_configure(enable_gpio,ANCHOR_ENABLE_PIN,GPIO_INT_DISABLE);
  return;
 }

 atomic_clear(&uart_enabled);
 uart_rx_disable(wire_uart);
 leds_off();
 hwinfo_clear_reset_cause();
 printk("System OFF, wake on D0 low\n");
 sys_poweroff();
}
#endif

#if defined(CONFIG_BOARD_XIAO_NRF54L15)
static void phone_poll(void)
{
 static int64_t advertised_at, reported_at;
 static bool reported;
 const int64_t now = k_uptime_get();
 if (started && bt_enable_level == 0 && now >= advertised_at) {
  phone_cue_poll_advertising();
  advertised_at = now + 1000;
 }

 if (!role_active || !atomic_get(&central_active) || !bench_wire_baud(atomic_get(&at_baud))) {
  reported = false;
  return;
 }
 uint8_t browse[4];
 if (phone_take_browse_request(browse)) {
  char line[11] = "RB";
  bin2hex(browse, sizeof(browse), line + 2, sizeof(line) - 2);
  uart_reply(line);
 }
 uint8_t edit[PHONE_INPUT_EDIT_SIZE];
 if (phone_take_input_edit(edit)) {
  /* Seven bytes fit in ten unpadded Base64 characters. The trainer parser
   * accepts only short control lines alongside its binary frames. */
  static const char alphabet[] =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  char line[12] = "E";
  uint32_t bits = 0;
  unsigned available = 0;
  unsigned at = 1;
  for (size_t i = 0; i < sizeof(edit); ++i) {
   bits = (bits << 8) | edit[i];
   available += 8;
   while (available >= 6) {
    available -= 6;
    line[at++] = alphabet[(bits >> available) & 63u];
   }
  }
  line[at] = alphabet[(bits << (6 - available)) & 63u];
  uart_reply(line);
 }
 const bool requested = phone_monitor_requested();
 if (requested != reported || (requested && now >= reported_at)) {
  uart_reply(requested ? "RIO:1" : "RIO:0");
  reported = requested;
  reported_at = now + 1000;
 }
}
#endif

static void host_poll(void){
 if (baud_probe_deadline && k_uptime_get()>=baud_probe_deadline) {
  ++caps_timeouts;
  printk("CAPS baud probe timed out; returning to 57600\n");
  reset_host();
 }
 int en=bt_enable_read();
 if(en>=0&&en!=bt_enable_level){
  bt_enable_level=en;
  en_transitions++;
#if ANCHOR_NRF54
  if(!en)host_enable_seen=true;
  printk("BT_EN D0=%s (%d)\n",en?"HIGH":"LOW",en);
#else
  printk("BT_EN P0.02=%s (%d)\n",en?"HIGH":"LOW",en);
#endif
  sleep_state=en?"countdown":"idle";
  if(en){
   reset_host();
   sleep_at=k_uptime_get()+2500;
   atomic_set(&sleep_pending,1);
  }else{
   sleep_at=0;
   atomic_clear(&sleep_pending);
  }
 }
 if(atomic_get(&lost_pending)&&atomic_cas(&lost_pending,1,0))uart_reply("DisConnected");
 if(atomic_get(&link_pending)&&atomic_cas(&link_pending,1,0)&&atomic_get(&central_active)){
  address_reply("Connected:",peer_mac);atomic_set(&stream_ready,1);k_sem_give(&frame_ready);
 }
 if(atomic_get(&discovery_requested)&&found_mac[0]){address_reply("OK+DISC:",found_mac);found_mac[0]=0;atomic_clear(&discovery_requested);bt_le_scan_stop();atomic_clear(&link_state);uart_reply("OK+DISCE");}
 else if(atomic_get(&discovery_requested)&&k_uptime_get()>=discovery_until){atomic_clear(&discovery_requested);bt_le_scan_stop();atomic_clear(&link_state);uart_reply("OK+DISCE");}
 if(scan_after&&k_uptime_get()>=scan_after){scan_after=0;scan();}
 if(wake_until&&k_uptime_get()>=wake_until){wake_until=0;atomic_clear(&wake_pulse);}
#if defined(CONFIG_BOARD_XIAO_BLE)
 if(sleep_at&&k_uptime_get()>=sleep_at&&en==1&&!update_authorized&&!peer){
  /* Only an open USB diagnostic session inhibits sleep, not supply voltage. */
  uint32_t dtr=0;
  if((NRF_POWER->USBREGSTATUS & POWER_USBREGSTATUS_VBUSDETECT_Msk) && !uart_line_ctrl_get(console,UART_LINE_CTRL_DTR,&dtr) && dtr){
   sleep_state="usb_dtr";atomic_clear(&sleep_pending);
  }else{
   sleep_attempts++;sleep_state="shutdown";
   if(started){int e=bt_disable();bt_disable_result=e;if(e){atomic_set(&error_led,1);sleep_at=k_uptime_get()+2500;return;}started=false;}
   if(bt_enable_read()!=1){sleep_at=0;atomic_clear(&sleep_pending);return;}
   atomic_clear(&uart_enabled);uart_rx_disable(wire_uart);
   leds_off();
   /* Stop PWM and hold the active-low LEDs off through System OFF. */
   NRF_PWM0->TASKS_STOP=1;
   NRF_PWM0->ENABLE=0;
   nrf_gpio_pin_set(26);nrf_gpio_cfg_output(26);
   nrf_gpio_pin_set(30);nrf_gpio_cfg_output(30);
   nrf_gpio_pin_set(6);nrf_gpio_cfg_output(6);
   nrf_gpio_cfg_sense_input(2,NRF_GPIO_PIN_PULLUP,NRF_GPIO_PIN_SENSE_LOW);
   NRF_POWER->GPREGRET2=0xA6;
   sys_poweroff();
  }
 }
#elif ANCHOR_NRF54
 if(host_enable_seen&&sleep_at&&k_uptime_get()>=sleep_at&&en==1&&!peer){
  sleep_until_host_enabled();
 }
#endif
}

int main(void){
 heartbeat_result=led_init();
 uint32_t lo=nrf_ficr_deviceaddr_get(NRF_FICR,0),hi=nrf_ficr_deviceaddr_get(NRF_FICR,1);
 for(int i=0;i<4;i++)anchor_identity.a.val[i]=(lo>>(8*i))&0xff;
 anchor_identity.a.val[4]=hi&0xff;anchor_identity.a.val[5]=((hi>>8)&0x3f)|0xc0;anchor_identity.type=BT_ADDR_LE_RANDOM;
 bt_id_create(&anchor_identity,NULL);
 uart_irq_callback_user_data_set(console,serial_irq,NULL);uart_irq_rx_enable(console);k_sem_init(&at_ready,0,1);
 printk("ANCHOR USB READY\n");
#if ANCHOR_NRF54
 hwinfo_get_reset_cause(&reset_cause);
 printk("BUILD: ANCHOR_XIAO_" CONFIG_SOC " wake=%u\n",!!(reset_cause & RESET_LOW_POWER_WAKE));
 int en_init=bt_enable_init();
 if(!en_init) bt_enable_level=bt_enable_read();
 host_enable_seen=bt_enable_level==0;
 printk("BT_EN D0 input init=%d raw=%d\n",en_init,bt_enable_level);
#else
 printk("BUILD: ANCHOR_UART_AT_RXPOOL_AUTO_START_XIAO_PWM_LED_SYSTEM_OFF\n");
 printk("EARLY_GPIO reset=%08x board-vcc-control=%d\n",(unsigned)startup_reset,vcc_level());
 int en_init=bt_enable_init();
 printk("BT_EN P0.02 input init=%d\n",en_init);
 if(!en_init){bt_enable_level=bt_enable_read();printk("BT_EN P0.02=%s (%d)\n",bt_enable_level?"HIGH":"LOW",bt_enable_level);}
 if(startup_reset & POWER_RESETREAS_OFF_Msk){atomic_set(&wake_pulse,1);wake_until=k_uptime_get()+500;}
 if(bt_enable_level==1){sleep_state="countdown";sleep_at=k_uptime_get()+2500;atomic_set(&sleep_pending,1);}
#endif
 int uart_result=wire_start();
 int64_t next_uart_retry=k_uptime_get()+500;
 int64_t next=0, diagnostics_poll_at=0;while(1){
  if (k_uptime_get() >= diagnostics_poll_at) {
   bt_conn_foreach(BT_CONN_TYPE_LE, poll_yacht_diagnostics, NULL);
   bt_conn_foreach(BT_CONN_TYPE_LE, poll_audio_discovery, NULL);
   bt_conn_foreach(BT_CONN_TYPE_LE, poll_audio_ready, NULL);
   if (need_audio_peer()) scan();
   diagnostics_poll_at = k_uptime_get() + 1000;
  }
  host_poll();
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
  phone_poll();
#endif
  if(!heartbeat_result)leds_tick();
  commands();run_headphone_commands();if(atomic_get(&uart_enabled))uart_commands();if(!atomic_get(&uart_enabled)&&uart_start_retries<5&&k_uptime_get()>=next_uart_retry){uart_start_retries++;uart_result=wire_start();next_uart_retry=k_uptime_get()+500;printk("UART startup retry=%u result=%d\n",uart_start_retries,uart_result);}if(start_requested&&!started){start_requested=false;printk("BT starting\n");int e=start_bluetooth();printk("BT init=%d\n",e);if(!e){started=true;scan();}}if(k_uptime_get()>=next){printk("STATS packets=%ld bytes=%ld\n",(long)atomic_get(&packets),(long)atomic_get(&bytes));uint16_t ch[8];size_t len;k_spinlock_key_t key=k_spin_lock(&sample_lock);memcpy(ch,latest,sizeof(ch));len=latest_len;k_spin_unlock(&sample_lock,key);
 printk("FRAMES valid=%ld invalid=%ld boot=%ld len=%u channels=%u,%u,%u,%u,%u,%u,%u,%u\n",(long)atomic_get(&valid),(long)atomic_get(&invalid),(long)atomic_get(&boot),(unsigned)len,ch[0],ch[1],ch[2],ch[3],ch[4],ch[5],ch[6],ch[7]);printk("UART done=%ld abort=%ld error=%ld skipped=%ld\n",(long)atomic_get(&uart_done),(long)atomic_get(&uart_abort),(long)atomic_get(&uart_error),(long)atomic_get(&uart_skipped));next=k_uptime_get()+2000;}
#if defined(CONFIG_BOARD_XIAO_NRF54L15)
  /* Keep one owner for the AT parser. A complete UART line can update the
   * RIO register immediately without waiting for the housekeeping timeout. */
  k_sem_take(&at_ready, K_MSEC(10));
#else
  k_sleep(K_MSEC(10));
#endif
 }
}
