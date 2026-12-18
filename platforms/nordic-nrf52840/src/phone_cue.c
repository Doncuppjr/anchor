#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/atomic.h>
#include <zephyr/sys/util.h>
#include <string.h>

#include "phone_cue.h"

#if defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
#include <zephyr/bluetooth/hci.h>
#include <sdc_hci_vs.h>
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT)
#include <zephyr/drivers/timer/nrf_grtc_timer.h>
#endif
#endif

#define CUE_SERVICE BT_UUID_128_ENCODE(0x18b3a100, 0xaac4, 0x471d, 0x930c, 0x27ad9d82720a)
#define CUE_EVENT BT_UUID_128_ENCODE(0x18b3a101, 0xaac4, 0x471d, 0x930c, 0x27ad9d82720a)
#define CUE_ACK BT_UUID_128_ENCODE(0x18b3a102, 0xaac4, 0x471d, 0x930c, 0x27ad9d82720a)

#define GPS_EVENT BT_UUID_128_ENCODE(0x18b3a103, 0xaac4, 0x471d, 0x930c, 0x27ad9d82720a)
#define MONITOR_EVENT BT_UUID_128_ENCODE(0x18b3a104, 0xaac4, 0x471d, 0x930c, 0x27ad9d82720a)
#define BROWSE_REQUEST BT_UUID_128_ENCODE(0x18b3a105, 0xaac4, 0x471d, 0x930c, 0x27ad9d82720a)
#define INPUT_EDIT BT_UUID_128_ENCODE(0x18b3a106, 0xaac4, 0x471d, 0x930c, 0x27ad9d82720a)
#define GPS_PACKET_SIZE 20
#define BROWSE_REQUEST_SIZE 4

static atomic_t gps_subscribed;
static atomic_t monitor_subscribed;
K_MSGQ_DEFINE(gps_messages, GPS_PACKET_SIZE, 48, 1);

static void gps_subscription(const struct bt_gatt_attr *attr, uint16_t value)
{
 ARG_UNUSED(attr);
 atomic_set(&gps_subscribed, value == BT_GATT_CCC_NOTIFY);
}

static void monitor_subscription(const struct bt_gatt_attr *attr, uint16_t value)
{
 ARG_UNUSED(attr);
 atomic_set(&monitor_subscribed, value == BT_GATT_CCC_NOTIFY);
}

bool phone_monitor_requested(void)
{
 return atomic_get(&monitor_subscribed);
}

K_MSGQ_DEFINE(browse_requests, BROWSE_REQUEST_SIZE, 4, 1);

#if defined(CONFIG_BOARD_XIAO_NRF54L15) && defined(CONFIG_RTT_CONSOLE)
// These two functions run on the UART service path. The token pairs the request and reply.
static bool monitor_clock_pending;
static uint8_t monitor_clock_token;
static uint32_t monitor_clock_anchor_tx;
#endif

bool phone_take_browse_request(uint8_t request[BROWSE_REQUEST_SIZE])
{
 if (k_msgq_get(&browse_requests, request, K_NO_WAIT)) return false;
#if defined(CONFIG_BOARD_XIAO_NRF54L15) && defined(CONFIG_RTT_CONSOLE)
 if (request[1] == 0 && sys_get_le16(request + 2) == 0xf17e) {
  monitor_clock_token = request[0];
  monitor_clock_anchor_tx = k_uptime_get_32();
  monitor_clock_pending = true;
 }
#endif
 return true;
}

static ssize_t receive_browse_request(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                      const void *data, uint16_t length, uint16_t offset,
                                      uint8_t flags)
{
 ARG_UNUSED(conn);
 ARG_UNUSED(attr);
 if (offset || (flags & BT_GATT_WRITE_FLAG_PREPARE))
  return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
 if (length != BROWSE_REQUEST_SIZE) return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
 const uint8_t *request = data;
 if (request[1] > 5 || !atomic_get(&gps_subscribed))
  return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
 if (k_msgq_put(&browse_requests, request, K_NO_WAIT) != 0)
  return BT_GATT_ERR(BT_ATT_ERR_INSUFFICIENT_RESOURCES);
 return length;
}

K_MSGQ_DEFINE(input_edits, PHONE_INPUT_EDIT_SIZE, 1, 1);

bool phone_take_input_edit(uint8_t request[PHONE_INPUT_EDIT_SIZE])
{
 return k_msgq_get(&input_edits, request, K_NO_WAIT) == 0;
}

static ssize_t receive_input_edit(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                  const void *data, uint16_t length, uint16_t offset,
                                  uint8_t flags)
{
 ARG_UNUSED(conn);
 ARG_UNUSED(attr);
 if (offset || (flags & BT_GATT_WRITE_FLAG_PREPARE))
  return BT_GATT_ERR(BT_ATT_ERR_INVALID_OFFSET);
 if (length != PHONE_INPUT_EDIT_SIZE) return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
 if (!atomic_get(&gps_subscribed)) return BT_GATT_ERR(BT_ATT_ERR_VALUE_NOT_ALLOWED);
 if (k_msgq_put(&input_edits, data, K_NO_WAIT) != 0)
  return BT_GATT_ERR(BT_ATT_ERR_INSUFFICIENT_RESOURCES);
 return length;
}

static ssize_t receive_ack(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                           const void *buf, uint16_t len, uint16_t offset, uint8_t flags)
{
 if (offset || len != 4) {
  return BT_GATT_ERR(BT_ATT_ERR_INVALID_ATTRIBUTE_LEN);
 }
 const uint8_t *data = buf;
 const uint32_t round_trip = k_uptime_get_32() - sys_get_le32(data);
 printk("PHONE_ACK stamp_ms=%u rtt_ms=%u\n", sys_get_le32(data), round_trip);
 return len;
}

BT_GATT_SERVICE_DEFINE(phone_cue_service,
 BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(CUE_SERVICE)),
 BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(CUE_EVENT), BT_GATT_CHRC_NOTIFY,
                        BT_GATT_PERM_NONE, NULL, NULL, NULL),
 BT_GATT_CCC(NULL, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
 BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(CUE_ACK), BT_GATT_CHRC_WRITE_WITHOUT_RESP,
                        BT_GATT_PERM_WRITE, NULL, receive_ack, NULL),
 BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(GPS_EVENT), BT_GATT_CHRC_NOTIFY,
                        BT_GATT_PERM_NONE, NULL, NULL, NULL),
 BT_GATT_CCC(gps_subscription, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
 BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(MONITOR_EVENT), BT_GATT_CHRC_NOTIFY,
                        BT_GATT_PERM_NONE, NULL, NULL, NULL),
 BT_GATT_CCC(monitor_subscription, BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
 BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(BROWSE_REQUEST), BT_GATT_CHRC_WRITE,
                        BT_GATT_PERM_WRITE, NULL, receive_browse_request, NULL),
 BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(INPUT_EDIT), BT_GATT_CHRC_WRITE,
                        BT_GATT_PERM_WRITE_ENCRYPT, NULL, receive_input_edit, NULL)
);

static struct bt_uuid *const gps_event = BT_UUID_DECLARE_128(GPS_EVENT);
static struct bt_uuid *const monitor_event = BT_UUID_DECLARE_128(MONITOR_EVENT);

static bool monitor_packet(const uint8_t *packet)
{
 return packet[0] == 1 && (packet[1] == 4 || packet[1] == 13);
}

static void gps_notify(struct k_work *work)
{
 struct k_work_delayable *retry = k_work_delayable_from_work(work);
 uint8_t packet[GPS_PACKET_SIZE];
 while (k_msgq_peek(&gps_messages, packet) == 0) {
  if (atomic_get(&gps_subscribed)) {
   struct bt_gatt_notify_params params = {
    .uuid = gps_event,
    .attr = phone_cue_service.attrs,
    .data = packet,
    .len = sizeof(packet),
   };
   const int err = bt_gatt_notify_cb(NULL, &params);
   if (err == -ENOMEM || err == -EAGAIN) {
    k_work_schedule(retry, K_MSEC(2));
    return;
   }
  }
  k_msgq_get(&gps_messages, packet, K_NO_WAIT);
 }
}

K_WORK_DELAYABLE_DEFINE(gps_work, gps_notify);

#define LIVE_SENSOR_SLOTS 129
struct live_sample {
 uint8_t data[GPS_PACKET_SIZE];
 uint32_t received_at;
 bool pending;
};
static struct live_sample sensor_live[LIVE_SENSOR_SLOTS];
struct channel_register {
 int16_t values[8];
 uint32_t radio_stamp, received_at;
 uint16_t source_sequence;
 uint8_t type;
 bool valid;
};
static struct channel_register channel_live;
static uint16_t monitor_output_sequence;
static void channel_notify(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(channel_work, channel_notify);

#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT) && defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
static atomic_t phone_event_interval_us, channel_timer_event_us, channel_work_event_us;
static atomic_t channel_event_ready;
#if defined(CONFIG_RTT_CONSOLE)
enum channel_decision {
 CHANNEL_TICK = 1, CHANNEL_WORK_PENDING, CHANNEL_NO_SUBSCRIBER, CHANNEL_IN_FLIGHT,
 CHANNEL_NO_UPDATE, CHANNEL_STALE_UPDATE, CHANNEL_SUBMITTED, CHANNEL_SEND_ERROR,
 CHANNEL_MISSED_DEADLINE
};
struct phone_channel_event {
 uint32_t event_us;
 uint16_t counter, sequence;
 uint8_t decision;
 int8_t error;
 uint16_t reserved;
};
static volatile struct phone_channel_event phone_channel_event_trace[1024];
static atomic_t channel_timer_counter, channel_work_counter;

static void trace_channel_decision(uint16_t counter, uint8_t decision, uint16_t sequence, int error)
{
 volatile struct phone_channel_event *event =
     &phone_channel_event_trace[counter % ARRAY_SIZE(phone_channel_event_trace)];
 if (event->counter != counter || !event->event_us) return;
 event->sequence = sequence;
 event->error = CLAMP(error, INT8_MIN, INT8_MAX);
 event->decision = decision;
}
#endif
static volatile uint32_t phone_bench_lead_us = 1800;

static uint32_t channel_event_lead_us(uint32_t interval_us)
{
 return MIN(phone_bench_lead_us, interval_us / 2);
}

static void channel_event_tick(struct k_timer *timer)
{
 ARG_UNUSED(timer);
 const uint32_t period = atomic_get(&phone_event_interval_us);
 if (!period || !atomic_get(&channel_event_ready)) return;
 const uint32_t event = atomic_add(&channel_timer_event_us, period);
 atomic_set(&channel_work_event_us, event);
#if defined(CONFIG_RTT_CONSOLE)
 const uint16_t counter = atomic_inc(&channel_timer_counter);
 atomic_set(&channel_work_counter, counter);
 phone_channel_event_trace[counter % ARRAY_SIZE(phone_channel_event_trace)] =
     (struct phone_channel_event){.event_us = event, .counter = counter,
                                  .decision = CHANNEL_TICK};
 if (!phone_monitor_requested()) trace_channel_decision(counter, CHANNEL_NO_SUBSCRIBER, 0, 0);
 else if (k_work_schedule(&channel_work, K_NO_WAIT) == 0)
  trace_channel_decision(counter, CHANNEL_WORK_PENDING, 0, 0);
#else
 if (phone_monitor_requested()) k_work_schedule(&channel_work, K_NO_WAIT);
#endif
}
K_TIMER_DEFINE(channel_event_timer, channel_event_tick, NULL);
#endif

static unsigned sensor_cursor;
static struct k_spinlock live_lock;
static atomic_t channel_in_flight, sensor_in_flight, live_sequence;

#if defined(CONFIG_BOARD_XIAO_NRF54L15) && defined(CONFIG_RTT_CONSOLE)
// Bench-only timestamps readable over SWD without traffic on the tested link.
struct phone_monitor_timing {
 uint32_t received, submitted, completed;
 uint16_t sequence, interval;
};

static volatile struct phone_monitor_timing phone_monitor_trace[2048];
static volatile uint16_t phone_interval;
static uint16_t monitor_flight_sequence;
struct monitor_build_timing {
 uint32_t radio_stamp;
 uint16_t sequence, source_sequence, frame_us;
 int16_t event_lead_us;
};
static volatile struct monitor_build_timing phone_monitor_build_trace[2048];
#endif

#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT) && defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
static atomic_t channel_phase_locked;

static void phone_monitor_set_interval(uint32_t interval_us)
{
 if (interval_us == atomic_get(&phone_event_interval_us)) return;
 atomic_clear(&channel_event_ready);
 atomic_clear(&channel_phase_locked);
 k_timer_stop(&channel_event_timer);
 k_work_cancel_delayable(&channel_work);
 atomic_clear(&channel_work_event_us);
 atomic_set(&phone_event_interval_us, interval_us);
#if defined(CONFIG_BOARD_XIAO_NRF54L15) && defined(CONFIG_RTT_CONSOLE)
 phone_interval = interval_us % 1250u ? 0 : interval_us / 1250u;
#endif
 if (!interval_us) return;

 /* Pace at the negotiated interval until the controller reports its phase.
  * This also covers controllers that temporarily stop reporting events. */
 const uint32_t now = (uint32_t)k_ticks_to_us_floor64(k_uptime_ticks());
 atomic_set(&channel_timer_event_us, now + interval_us);
 atomic_set(&channel_event_ready, 1);
 k_timer_start(&channel_event_timer, K_USEC(interval_us - channel_event_lead_us(interval_us)),
               K_USEC(interval_us));
}

static void phone_le_param_updated(struct bt_conn *conn, uint16_t interval,
                                   uint16_t latency, uint16_t timeout)
{
 ARG_UNUSED(latency);
 ARG_UNUSED(timeout);
 struct bt_conn_info info;
 if (!bt_conn_get_info(conn, &info) && info.role == BT_CONN_ROLE_PERIPHERAL) {
  phone_monitor_set_interval(interval * 1250u);
  printk("RIO_INTERVAL applied_units=%u latency=%u\n", interval, latency);
 }
}
#if defined(CONFIG_BT_SHORTER_CONNECTION_INTERVALS)
static void phone_conn_rate_changed(struct bt_conn *conn, uint8_t status,
                                    const struct bt_conn_le_conn_rate_changed *params)
{
 struct bt_conn_info info;
 if (!status && !bt_conn_get_info(conn, &info) && info.role == BT_CONN_ROLE_PERIPHERAL) {
  phone_monitor_set_interval(params->interval_us);
  printk("RIO_SCI interval_us=%u\n", params->interval_us);
 }
}
#endif

#endif

#if defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
struct phone_qos_event {
 uint32_t stamp;
 uint16_t counter, handle, good, bad, nak;
 uint8_t frequency, timeout;
};

static volatile struct phone_qos_event phone_qos_trace[2048];
static atomic_t phone_qos_handle = ATOMIC_INIT(UINT16_MAX);
static unsigned phone_qos_cursor;

static bool phone_qos_event(struct net_buf_simple *buffer)
{
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT)
 if (buffer->len >= 1 + sizeof(sdc_hci_subevent_vs_conn_anchor_point_update_report_t) &&
     buffer->data[0] == SDC_HCI_SUBEVENT_VS_CONN_ANCHOR_POINT_UPDATE_REPORT) {
  const sdc_hci_subevent_vs_conn_anchor_point_update_report_t *event = (const void *)(buffer->data + 1);
  const uint32_t interval = atomic_get(&phone_event_interval_us);
  if (event->conn_handle == atomic_get(&phone_qos_handle) && interval) {
   uint64_t next_event = event->anchor_point_us - z_nrf_grtc_timer_startup_value_get() + interval;
   const uint64_t now = k_ticks_to_us_floor64(k_uptime_ticks());
   const uint32_t lead = channel_event_lead_us(interval);
   const uint32_t extra = next_event <= now + lead ? (now + lead - next_event) / interval + 1 : 0;
   next_event += extra * interval;
#if defined(CONFIG_RTT_CONSOLE)
   atomic_set(&channel_timer_counter, event->event_counter + 1 + extra);
#endif
   atomic_set(&channel_timer_event_us, (uint32_t)next_event);
   atomic_set(&channel_phase_locked, 1);
   atomic_set(&channel_event_ready, 1);
   k_timer_start(&channel_event_timer, K_TIMEOUT_ABS_US(next_event - lead), K_USEC(interval));
  }
  return true;
 }
#endif
 if (buffer->len < 1 + sizeof(sdc_hci_subevent_vs_qos_conn_event_report_t) ||
     buffer->data[0] != SDC_HCI_SUBEVENT_VS_QOS_CONN_EVENT_REPORT) return false;
 const sdc_hci_subevent_vs_qos_conn_event_report_t *event = (const void *)(buffer->data + 1);
 if (event->conn_handle == atomic_get(&phone_qos_handle)) {
  phone_qos_trace[phone_qos_cursor++ % ARRAY_SIZE(phone_qos_trace)] =
      (struct phone_qos_event){.stamp = k_uptime_get_32(), .counter = event->event_counter,
          .handle = event->conn_handle, .good = event->crc_ok_count, .bad = event->crc_error_count,
          .nak = event->nak_count, .frequency = event->channel_index, .timeout = event->rx_timeout};
 }
 return true;
}

static void phone_qos_init(void)
{
 struct net_buf *cmd = bt_hci_cmd_alloc(K_NO_WAIT);
 if (!cmd) return;
 bt_hci_register_vnd_evt_cb(phone_qos_event);
 net_buf_add_u8(cmd, 1);
 printk("RIO_QOS enabled=%d\n",
        bt_hci_cmd_send_sync(SDC_HCI_OPCODE_CMD_VS_QOS_CONN_EVENT_REPORT_ENABLE, cmd, NULL));
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT)
 cmd = bt_hci_cmd_alloc(K_NO_WAIT);
 if (cmd) {
  net_buf_add_u8(cmd, 1);
  printk("RIO_EVENT_CLOCK result=%d\n",
         bt_hci_cmd_send_sync(SDC_HCI_OPCODE_CMD_VS_CONN_ANCHOR_POINT_UPDATE_EVENT_REPORT_ENABLE,
                              cmd, NULL));
 }
#endif
}

static void phone_qos_connected(struct bt_conn *conn, uint8_t err)
{
 if (err) return;
 struct bt_conn_info info;
 uint16_t handle;
 if (!bt_conn_get_info(conn, &info) && info.role == BT_CONN_ROLE_PERIPHERAL &&
     !bt_hci_get_conn_handle(conn, &handle)) {
  atomic_set(&phone_qos_handle, handle);
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT)
  phone_monitor_set_interval(info.le.interval_us);
  printk("RIO_INTERVAL connected_us=%u\n", info.le.interval_us);
#endif
 }
}
#endif

static void phone_disconnected(struct bt_conn *conn, uint8_t reason)
{
 ARG_UNUSED(reason);
 struct bt_conn_info info;
 if (bt_conn_get_info(conn, &info) || info.role != BT_CONN_ROLE_PERIPHERAL) return;
#if defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
 atomic_set(&phone_qos_handle, UINT16_MAX);
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT)
 phone_monitor_set_interval(0);
#endif
#endif
 atomic_clear(&channel_in_flight);
 atomic_clear(&sensor_in_flight);
 k_spinlock_key_t key = k_spin_lock(&live_lock);
 channel_live.valid = false;
 for (unsigned i = 0; i < LIVE_SENSOR_SLOTS; ++i) sensor_live[i].pending = false;
 k_spin_unlock(&live_lock, key);
}

BT_CONN_CB_DEFINE(phone_live_callbacks) = {
 .disconnected = phone_disconnected,
#if defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
 .connected = phone_qos_connected,
#endif
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT) && defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
 .le_param_updated = phone_le_param_updated,
#if defined(CONFIG_BT_SHORTER_CONNECTION_INTERVALS)
 .conn_rate_changed = phone_conn_rate_changed,
#endif
#endif
};
static void live_work(struct k_work *work);
K_WORK_DELAYABLE_DEFINE(sensor_work, live_work);

static bool channel_clock_active(void)
{
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT) && defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
 return atomic_get(&channel_event_ready);
#else
 return false;
#endif
}

static void live_done(struct bt_conn *conn, void *context)
{
 ARG_UNUSED(conn);
 const uintptr_t ticket = (uintptr_t)context;
 const bool monitor = ticket & 1;
 atomic_t *in_flight = monitor ? &channel_in_flight : &sensor_in_flight;
#if defined(CONFIG_BOARD_XIAO_NRF54L15) && defined(CONFIG_RTT_CONSOLE)
 if (monitor && (uintptr_t)atomic_get(in_flight) == ticket) {
  const uint16_t seq = monitor_flight_sequence;
  volatile struct phone_monitor_timing *trace =
      &phone_monitor_trace[seq % ARRAY_SIZE(phone_monitor_trace)];
  if (trace->sequence == seq) trace->completed = k_uptime_get_32();
 }
#endif
 if (atomic_cas(in_flight, ticket, 0) && !monitor)
  k_work_schedule(&sensor_work, K_NO_WAIT);
}

static void channel_notify(struct k_work *work)
{
 ARG_UNUSED(work);
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT) && defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER) && defined(CONFIG_RTT_CONSOLE)
 const uint16_t event_counter = atomic_get(&channel_work_counter);
#define RIO_DECISION(decision, seq, error) do { \
 if (channel_clock_active()) trace_channel_decision(event_counter, decision, seq, error); \
 } while (0)
#else
#define RIO_DECISION(decision, seq, error) do { } while (0)
#endif
 if (!phone_monitor_requested()) {
  RIO_DECISION(CHANNEL_NO_SUBSCRIBER, 0, 0);
  return;
 }
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT) && defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
 if (channel_clock_active()) {
  const uint32_t event_us = atomic_get(&channel_work_event_us);
  const uint32_t now = (uint32_t)k_ticks_to_us_floor64(k_uptime_ticks());
  if (!event_us || (int32_t)(event_us - now) <= 0) {
   RIO_DECISION(CHANNEL_MISSED_DEADLINE, 0, 0);
   return;
  }
 }
#endif
 const uint32_t ticket = ((atomic_inc(&live_sequence) | BIT(30)) << 1) | 1u;
 if (!atomic_cas(&channel_in_flight, 0, ticket)) {
  RIO_DECISION(CHANNEL_IN_FLIGHT, 0, 0);
  return;
 }
 k_spinlock_key_t key = k_spin_lock(&live_lock);
 /* Each send reads a complete sample. Holding the source timestamp makes
  * repeats distinguishable from fresh input and preserves the sample age. */
 const struct channel_register snapshot = channel_live;
 k_spin_unlock(&live_lock, key);

 if (!snapshot.valid) {
  RIO_DECISION(CHANNEL_NO_UPDATE, 0, 0);
  atomic_cas(&channel_in_flight, ticket, 0);
  return;
 }
#if defined(CONFIG_BOARD_XIAO_NRF54L15) && defined(CONFIG_RTT_CONSOLE)
 const uint32_t build_start = k_cycle_get_32();
#endif
 const uint16_t out_seq = monitor_output_sequence;
 uint8_t packet[GPS_PACKET_SIZE] = {1, snapshot.type};
 sys_put_le16(out_seq, packet + 2);
 if (snapshot.type == 13) {
  sys_put_le32(snapshot.radio_stamp, packet + 4);
  for (unsigned pair = 0; pair < 4; ++pair) {
   const uint32_t low = (uint16_t)snapshot.values[pair * 2] & 0xfff;
   const uint32_t high = (uint16_t)snapshot.values[pair * 2 + 1] & 0xfff;
   sys_put_le24(low | (high << 12), packet + 8 + pair * 3);
  }
 } else {
  for (unsigned i = 0; i < 8; ++i) sys_put_le16(snapshot.values[i], packet + 4 + i * 2);
 }

 struct bt_gatt_notify_params params = {
  .uuid = monitor_event,
  .attr = phone_cue_service.attrs,
  .data = packet,
  .len = sizeof(packet),
  .func = live_done,
  .user_data = (void *)(uintptr_t)ticket,
 };
#if defined(CONFIG_BOARD_XIAO_NRF54L15) && defined(CONFIG_RTT_CONSOLE)
 const uint16_t frame_us = k_cyc_to_us_ceil32(k_cycle_get_32() - build_start);
 const unsigned index = out_seq % ARRAY_SIZE(phone_monitor_trace);
 int32_t lead_us = 0;
#if defined(CONFIG_BT_CTLR_SDC_CONN_ANCHOR_POINT_REPORT) && defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
 if (channel_clock_active()) {
  const uint32_t now_us = (uint32_t)k_ticks_to_us_floor64(k_uptime_ticks());
  lead_us = (int32_t)((uint32_t)atomic_get(&channel_work_event_us) - now_us);
 }
#endif
 monitor_flight_sequence = out_seq;
 phone_monitor_build_trace[index] = (struct monitor_build_timing){
    .radio_stamp = snapshot.radio_stamp, .sequence = out_seq,
    .source_sequence = snapshot.source_sequence, .frame_us = frame_us,
    .event_lead_us = CLAMP(lead_us, INT16_MIN, INT16_MAX)};
 phone_monitor_trace[index] = (struct phone_monitor_timing){
    .received = snapshot.received_at, .submitted = k_uptime_get_32(),
    .sequence = out_seq, .interval = phone_interval};
#endif
 const int err = bt_gatt_notify_cb(NULL, &params);
 if (!err) {
  RIO_DECISION(CHANNEL_SUBMITTED, out_seq, 0);
  ++monitor_output_sequence;
  return;
 }

 RIO_DECISION(CHANNEL_SEND_ERROR, out_seq, err);
#undef RIO_DECISION
 if (!atomic_cas(&channel_in_flight, ticket, 0)) return;
 if (err == -ENOMEM || err == -EAGAIN) {
  if (!channel_clock_active()) k_work_schedule(&channel_work, K_MSEC(2));
 }
}

static void live_work(struct k_work *work)
{
 ARG_UNUSED(work);
 if (!atomic_get(&gps_subscribed)) return;
 const uint32_t ticket = ((atomic_inc(&live_sequence) | BIT(30)) << 1);
 if (!atomic_cas(&sensor_in_flight, 0, ticket)) return;

 struct live_sample sample;
 struct live_sample *slot = NULL;
 k_spinlock_key_t key = k_spin_lock(&live_lock);
 const uint32_t now = k_uptime_get_32();
 for (unsigned count = 0; count < LIVE_SENSOR_SLOTS; ++count) {
  struct live_sample *candidate = &sensor_live[sensor_cursor];
  sensor_cursor = (sensor_cursor + 1) % LIVE_SENSOR_SLOTS;
  if (!candidate->pending) continue;
  if (now - candidate->received_at > 200) candidate->pending = false;
  else {
   slot = candidate;
   break;
  }
 }
 if (slot) {
  sample = *slot;
  slot->pending = false;
 }
 k_spin_unlock(&live_lock, key);

 if (!slot) {
  atomic_cas(&sensor_in_flight, ticket, 0);
  return;
 }
 struct bt_gatt_notify_params params = {
  .uuid = gps_event,
  .attr = phone_cue_service.attrs,
  .data = sample.data,
  .len = sizeof(sample.data),
  .func = live_done,
  .user_data = (void *)(uintptr_t)ticket,
 };
 const int err = bt_gatt_notify_cb(NULL, &params);
 if (!err || !atomic_cas(&sensor_in_flight, ticket, 0)) return;
 if (err == -ENOMEM || err == -EAGAIN) {
  key = k_spin_lock(&live_lock);
  if (!slot->pending) *slot = sample;
  k_spin_unlock(&live_lock, key);
  k_work_schedule(&sensor_work, K_MSEC(2));
 }
}

static void publish_live(struct live_sample *slot, const uint8_t *packet,
                         struct k_work_delayable *work)
{
 const uint32_t now = k_uptime_get_32();
 k_spinlock_key_t key = k_spin_lock(&live_lock);
 memcpy(slot->data, packet, GPS_PACKET_SIZE);
 slot->received_at = now;
 slot->pending = true;
 k_spin_unlock(&live_lock, key);
 k_work_reschedule(work, K_NO_WAIT);
}

void phone_gps_receive(const char* hex)
{
 uint8_t packet[GPS_PACKET_SIZE];
 if (strlen(hex) != sizeof(packet) * 2 ||
     hex2bin(hex, sizeof(packet) * 2, packet, sizeof(packet)) != sizeof(packet)) return;
 if (monitor_packet(packet)) {
  if (!phone_monitor_requested()) return;
  struct channel_register snapshot = {
   .received_at = k_uptime_get_32(),
   .source_sequence = sys_get_le16(packet + 2), .type = packet[1], .valid = true,
  };
  if (snapshot.type == 13) {
   snapshot.radio_stamp = sys_get_le32(packet + 4);
   for (unsigned pair = 0; pair < 4; ++pair) {
    const uint32_t packed = sys_get_le24(packet + 8 + pair * 3);
    const int32_t low = packed & 0xfff, high = packed >> 12;
    snapshot.values[pair * 2] = (low ^ 0x800) - 0x800;
    snapshot.values[pair * 2 + 1] = (high ^ 0x800) - 0x800;
   }
  } else {
   for (unsigned i = 0; i < 8; ++i) snapshot.values[i] = (int16_t)sys_get_le16(packet + 4 + i * 2);
  }
  k_spinlock_key_t key = k_spin_lock(&live_lock);
  channel_live = snapshot;
  k_spin_unlock(&live_lock, key);
  if (!channel_clock_active()) k_work_schedule(&channel_work, K_NO_WAIT);
  return;
 }
#if defined(CONFIG_BOARD_XIAO_NRF54L15) && defined(CONFIG_RTT_CONSOLE)
 if (packet[0] == 1 && packet[1] == 14 && monitor_clock_pending &&
     packet[2] == monitor_clock_token) {
  sys_put_le32(monitor_clock_anchor_tx, packet + 11);
  sys_put_le32(k_uptime_get_32(), packet + 15);
  packet[19] = 0xa1;
  monitor_clock_pending = false;
 }
#endif
 if (!atomic_get(&gps_subscribed)) return;
 if (packet[0] == 1 && (packet[1] == 11 || packet[1] == 12 || packet[1] == 16)) {
  const unsigned slot = packet[1] == 11 ? LIVE_SENSOR_SLOTS - 1 : packet[2];
  if (slot < LIVE_SENSOR_SLOTS) publish_live(&sensor_live[slot], packet, &sensor_work);
  return;
 }
 if (k_msgq_put(&gps_messages, packet, K_NO_WAIT) == 0) k_work_schedule(&gps_work, K_NO_WAIT);
}

int phone_cue_advertise(void)
{
 const struct bt_data ad[] = {
  BT_DATA_BYTES(BT_DATA_FLAGS, BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR),
  BT_DATA_BYTES(BT_DATA_UUID128_ALL, CUE_SERVICE),
 };
 static const struct bt_data sd[] = {
  BT_DATA(BT_DATA_NAME_COMPLETE, "Anchor RIO", sizeof("Anchor RIO") - 1),
 };
 return bt_le_adv_start(BT_LE_ADV_CONN_FAST_2, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
}

static void find_peripheral_link(struct bt_conn *conn, void *context)
{
 struct bt_conn_info info;
 if (bt_conn_get_info(conn, &info) == 0 &&
     info.state == BT_CONN_STATE_CONNECTED && info.role == BT_CONN_ROLE_PERIPHERAL) {
  *(bool *)context = true;
 }
}

void phone_cue_poll_advertising(void)
{
#if defined(CONFIG_BT_CTLR_SDC_QOS_CONN_EVENT_REPORT) && defined(CONFIG_BT_HCI_VS_EVT_USER)
 static bool qos_initialized;
 if (!qos_initialized) {
  phone_qos_init();
  qos_initialized = true;
 }
#endif
 bool connected = false;
 bt_conn_foreach(BT_CONN_TYPE_LE, find_peripheral_link, &connected);
 if (!connected) phone_cue_advertise();
}

int phone_cue_send(uint8_t id)
{
 uint8_t data[6] = {1, id}; /* protocol version and cue ID */
 const uint32_t sent_ms = k_uptime_get_32();
 sys_put_le32(sent_ms, &data[2]);
 /* Attribute 2 is the notification characteristic's value. */
 const int err = bt_gatt_notify(NULL, &phone_cue_service.attrs[2], data, sizeof(data));
 printk("PHONE_CUE id=%u stamp_ms=%u result=%d\n", id, sent_ms, err);
 return err;
}
