#include <canbus_rx.h>
#include <string.h>
#include <zephyr/drivers/can.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

/* ISO-TP protocol control information, ISO 15765-2 */
#define PCI_FF 0x10
#define PCI_CF 0x20

#define FF_PAYLOAD_LEN 6
#define CF_PAYLOAD_LEN 7
#define BLOCK_SIZE     CONFIG_ORB_LIB_CAN_ISOTP_BLOCKSIZE

/* Long enough for every pending reception to be given up on */
#define RECOVERY_TIME K_MSEC(5 * CONFIG_ISOTP_CR_TIMEOUT)

static const struct device *can_dev = DEVICE_DT_GET(DT_CHOSEN(zephyr_canbus));

static K_SEM_DEFINE(received_sem, 0, 10);
static uint8_t received[CONFIG_CAN_ISOTP_MAX_SIZE_BYTES];
static size_t received_len;

static ret_code_t
message_handler(can_message_t *message)
{
    received_len = message->size;
    memcpy(received, message->bytes, message->size);
    k_sem_give(&received_sem);

    return RET_SUCCESS;
}

static void
send_frame(uint32_t app_id, const uint8_t *data, uint8_t len)
{
    struct can_frame frame = {
        .id = CAN_ISOTP_STDID_DESTINATION((CONFIG_CAN_ISOTP_REMOTE_ID + app_id),
                                          CONFIG_CAN_ISOTP_LOCAL_ID),
        .dlc = len,
    };

    memcpy(frame.data, data, len);
    zassert_ok(can_send(can_dev, &frame, K_MSEC(100), NULL, NULL));
    k_msleep(1);
}

static void
send_first_frame(uint32_t app_id, uint8_t total_len)
{
    const uint8_t data[8] = {PCI_FF, total_len, 1, 2, 3, 4, 5, 6};

    send_frame(app_id, data, sizeof(data));
}

static void
send_consecutive_frame(uint32_t app_id, uint8_t sequence_number)
{
    const uint8_t data[8] = {PCI_CF | (sequence_number & 0xF)};

    send_frame(app_id, data, sizeof(data));
}

static void
expect_single_frame_received(uint32_t app_id)
{
    const uint8_t data[4] = {3, 0xA, 0xB, 0xC};

    send_frame(app_id, data, sizeof(data));

    zassert_ok(k_sem_take(&received_sem, K_MSEC(100)),
               "Message from app #%u not received", app_id);
    zassert_equal(received_len, 3);
    zassert_mem_equal(received, &data[1], 3);
}

ZTEST(isotp_rx, test_segmented_message)
{
    const uint8_t len = FF_PAYLOAD_LEN + 2 * CF_PAYLOAD_LEN;

    send_first_frame(0, len);
    send_consecutive_frame(0, 1);
    send_consecutive_frame(0, 2);

    zassert_ok(k_sem_take(&received_sem, K_MSEC(100)));
    zassert_equal(received_len, len);
}

/* A slow sender stays within the ISO-TP timeout between two frames but needs
 * much longer than that for a full block */
ZTEST(isotp_rx, test_slow_segmented_message)
{
    const uint8_t len = FF_PAYLOAD_LEN + BLOCK_SIZE * CF_PAYLOAD_LEN;

    send_first_frame(0, len);
    for (uint8_t i = 1; i <= BLOCK_SIZE; ++i) {
        k_msleep(CONFIG_ISOTP_CR_TIMEOUT * 3 / 4);
        send_consecutive_frame(0, i);
    }

    zassert_ok(k_sem_take(&received_sem, K_MSEC(100)));
    zassert_equal(received_len, len);
}

ZTEST(isotp_rx, test_one_interrupted_message)
{
    send_first_frame(0, 100);
    k_sleep(RECOVERY_TIME);

    expect_single_frame_received(1);
}

/* The transfer from app #1 is aborted while the RX thread is waiting for app
 * #0: once done with app #0, the thread must not wait for the rest of the
 * message from app #1. */
ZTEST(isotp_rx, test_two_interrupted_messages)
{
    send_first_frame(0, 100);
    send_first_frame(1, 100);

    /* app #0 completes a block, so its timeout expires after the one of app
     * #1 */
    k_msleep(CONFIG_ISOTP_CR_TIMEOUT / 2);
    for (uint8_t i = 1; i <= BLOCK_SIZE; ++i) {
        send_consecutive_frame(0, i);
    }
    k_sleep(RECOVERY_TIME);

    expect_single_frame_received(2);
}

static void *
setup(void)
{
    zassert_true(device_is_ready(can_dev));
    zassert_ok(can_set_mode(can_dev, CAN_MODE_LOOPBACK));
    zassert_ok(can_start(can_dev));
    zassert_equal(canbus_isotp_rx_init(message_handler), RET_SUCCESS);
    k_msleep(10);

    return NULL;
}

static void
before(void *fixture)
{
    ARG_UNUSED(fixture);
    k_sem_reset(&received_sem);
}

ZTEST_SUITE(isotp_rx, NULL, setup, before, NULL, NULL);
