#include <errno.h>
#include <string.h>
#include <zephyr/drivers/clock_control/nrf_clock_control.h>
#include <zephyr/irq.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/onoff.h>
#include <zephyr/sys/printk.h>
#include <nrfx_i2s.h>
#include "speaker.h"

#define I2S_NODE DT_NODELABEL(i2s0)

enum {
    BCLK_PIN = 17, LRCLK_PIN = 20, DATA_PIN = 22,
    FRAME_US = 21, /* sample clock = 1 MHz / 21 */
    DMA_FRAMES = 240,
    MAX_FRAMES = 477,
    CUE_PREBUFFER_BLOCKS = 5,
    STEREO_PREBUFFER_BLOCKS = 32,
    CUE_TAIL_WAIT_US = 48000,
    STEREO_TAIL_WAIT_US = 240000,
};
struct pcm_block {
    uint32_t samples[MAX_FRAMES];
    uint16_t frames, sequence;
    atomic_val_t epoch;
};

K_MSGQ_DEFINE(pcm_queue, sizeof(struct pcm_block), 48, 4);
static nrfx_i2s_t i2s = NRFX_I2S_INSTANCE(DT_REG_ADDR(I2S_NODE));
static uint32_t dma[2][DMA_FRAMES];
static struct {
    uint16_t sequence, offset;
    atomic_val_t epoch;
    bool valid;
} marks[2];
static struct pcm_block playing;
static unsigned position, dma_current;
static bool primed;
static atomic_t ready, enabled = ATOMIC_INIT(1), epoch, last_queued_us;
static atomic_t played, dropped, rebuffers, errors, stereo_buffering;

static uint32_t clock_us(void)
{
    return (uint32_t)k_ticks_to_us_floor64(k_uptime_ticks());
}

bool speaker_is_ready(void)
{
    return atomic_get(&ready) && atomic_get(&enabled);
}

void speaker_enable(bool on)
{
    atomic_set(&enabled, on);
    speaker_reset();
}

void speaker_reset(void)
{
    atomic_inc(&epoch);
    atomic_clear(&stereo_buffering);
    k_msgq_purge(&pcm_queue);
}

void speaker_queue(const int16_t samples[CUE_SAMPLES], uint16_t sequence)
{
    if (!speaker_is_ready()) return;

    atomic_clear(&stereo_buffering);

    /* 10 ms is 476 + 4/21 frames at the actual I2S clock. */
    const unsigned phase = sequence * 4U % 21U;
    struct pcm_block block = {
        .frames = 476 + (phase + 4 >= 21),
        .sequence = sequence,
        .epoch = atomic_get(&epoch),
    };
    for (unsigned i = 0; i < block.frames; ++i) {
        unsigned mapped = i * (CUE_SAMPLES - 1);
        unsigned at = mapped / (block.frames - 1);
        unsigned fraction = mapped % (block.frames - 1);
        int32_t first = samples[at];
        int32_t second = samples[MIN(at + 1, CUE_SAMPLES - 1)];
        uint32_t sample = (uint16_t)(first + (second - first) *
                                      (int32_t)fraction / (block.frames - 1));
        block.samples[i] = sample | (sample << 16);
    }
    atomic_set(&last_queued_us, clock_us());
    if (k_msgq_put(&pcm_queue, &block, K_NO_WAIT)) atomic_inc(&dropped);
}

void speaker_queue_stereo(const int16_t *samples, unsigned input_frames, uint16_t sequence)
{
    if (!speaker_is_ready()) return;
    atomic_set(&stereo_buffering, 1);
    /* 7.5 ms is 357 + 1/7 frames at 47.619 kHz. */
    struct pcm_block block = {
        .frames = 357 + (sequence % 7U == 6U),
        .sequence = sequence,
        .epoch = atomic_get(&epoch),
    };
    const unsigned intervals = block.frames - 1;
    for (unsigned i = 0; i < block.frames; ++i) {
        const unsigned mapped = i * (input_frames - 1);
        const unsigned at = mapped / intervals;
        const int32_t fraction = mapped % intervals;
        uint16_t pair[2];
        for (unsigned channel = 0; channel < 2; ++channel) {
            const int32_t a = samples[at * 2 + channel];
            const int32_t b = samples[MIN(at + 1, input_frames - 1) * 2 + channel];
            pair[channel] = a + (b - a) * fraction / (int32_t)intervals;
        }
        block.samples[i] = pair[0] | ((uint32_t)pair[1] << 16);
    }
    atomic_set(&last_queued_us, clock_us());
    if (k_msgq_put(&pcm_queue, &block, K_NO_WAIT)) atomic_inc(&dropped);
}

static void fill_dma(unsigned index, uint32_t now)
{
    unsigned written = 0;
    atomic_val_t current_epoch = atomic_get(&epoch);
    marks[index].valid = false;
    if (playing.epoch != current_epoch || !atomic_get(&enabled)) {
        playing.frames = 0;
        primed = false;
    }
    if (!primed && atomic_get(&enabled)) {
        unsigned queued = k_msgq_num_used_get(&pcm_queue);
        const bool stereo = atomic_get(&stereo_buffering);
        const unsigned prebuffer = stereo ? STEREO_PREBUFFER_BLOCKS : CUE_PREBUFFER_BLOCKS;
        const uint32_t tail_wait = stereo ? STEREO_TAIL_WAIT_US : CUE_TAIL_WAIT_US;
        primed = queued >= prebuffer ||
                 (queued && now - (uint32_t)atomic_get(&last_queued_us) >= tail_wait);
    }
    while (primed && written < DMA_FRAMES) {
        if (position >= playing.frames) {
            if (k_msgq_get(&pcm_queue, &playing, K_NO_WAIT)) {
                primed = false;
                atomic_inc(&rebuffers);
                break;
            }
            if (playing.epoch != current_epoch) {
                playing.frames = 0;
                continue;
            }
            position = 0;
            marks[index].sequence = playing.sequence;
            marks[index].offset = written;
            marks[index].epoch = current_epoch;
            marks[index].valid = true;
        }
        dma[index][written++] = playing.samples[position++];
    }
    memset(&dma[index][written], 0, (DMA_FRAMES - written) * sizeof(dma[index][0]));
}

static void dma_handler(const nrfx_i2s_buffers_t *released, uint32_t status)
{
    if (!(status & NRFX_I2S_STATUS_NEXT_BUFFERS_NEEDED)) return;
    uint32_t now = clock_us();
    if (released && released->p_tx_buffer) {
        dma_current = released->p_tx_buffer == dma[0] ? 1 : 0;
    } else if (!released) {
        atomic_inc(&errors);
    }
    if (marks[dma_current].valid && marks[dma_current].epoch == atomic_get(&epoch)) {
        speaker_trace(marks[dma_current].sequence, now + marks[dma_current].offset * FRAME_US);
        marks[dma_current].valid = false;
        atomic_inc(&played);
    }
    unsigned next = dma_current ^ 1U;
    fill_dma(next, now);
    const nrfx_i2s_buffers_t buffers = {.p_tx_buffer = dma[next], .buffer_size = DMA_FRAMES};
    if (nrfx_i2s_next_buffers_set(&i2s, &buffers)) atomic_inc(&errors);
}

int speaker_start(void)
{
    struct onoff_manager *clock = z_nrf_clock_control_get_onoff(CLOCK_CONTROL_NRF_SUBSYS_HF);
    static struct onoff_client client;
    sys_notify_init_spinwait(&client.notify);
    int result = onoff_request(clock, &client);
    if (result < 0) return result;
    while (sys_notify_fetch_result(&client.notify, &result) == -EAGAIN) k_sleep(K_MSEC(1));
    if (result < 0) return result;

    IRQ_CONNECT(DT_IRQN(I2S_NODE), DT_IRQ(I2S_NODE, priority), nrfx_i2s_irq_handler, &i2s, 0);
    nrfx_i2s_config_t config = NRFX_I2S_DEFAULT_CONFIG(BCLK_PIN, LRCLK_PIN,
        NRF_I2S_PIN_NOT_CONNECTED, DATA_PIN, NRF_I2S_PIN_NOT_CONNECTED);
    config.channels = NRF_I2S_CHANNELS_STEREO;
    config.irq_priority = DT_IRQ(I2S_NODE, priority);
    config.prescalers.mck_setup = NRF_I2S_MCK_32MDIV21;
    result = nrfx_i2s_init(&i2s, &config, dma_handler);
    if (result) return result;
    const nrfx_i2s_buffers_t buffers = {.p_tx_buffer = dma[0], .buffer_size = DMA_FRAMES};
    result = nrfx_i2s_start(&i2s, &buffers, 0);
    if (result) return result;
    atomic_set(&ready, 1);
    return 0;
}

void speaker_report(void)
{
    printk("PLAY ready=%ld enabled=%ld played=%ld drop=%ld rebuffer=%ld dmaerr=%ld queued=%u\n",
           (long)atomic_get(&ready), (long)atomic_get(&enabled), (long)atomic_get(&played),
           (long)atomic_get(&dropped), (long)atomic_get(&rebuffers), (long)atomic_get(&errors),
           k_msgq_num_used_get(&pcm_queue));
}
