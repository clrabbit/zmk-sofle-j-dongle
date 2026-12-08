/*
 * A second USB serial port on the dongle that switches the output from the PC, whichever output
 * is selected (ZMK Studio's own port only listens while USB is selected).
 *
 * One character in: 'u' = USB, 'b' = Bluetooth, 't' = toggle, '?' = just ask.
 * Reply: "output usb" or "output ble", the output now in use.
 */

#include <zephyr/device.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>

#include <zmk/endpoints.h>

static const struct device *const port = DEVICE_DT_GET(DT_CHOSEN(zmk_output_uart));
static atomic_t command;
static struct k_work work;

static void run(struct k_work *item) {
    switch (atomic_set(&command, 0)) {
    case 'u':
        zmk_endpoints_select_transport(ZMK_TRANSPORT_USB);
        break;
    case 'b':
        zmk_endpoints_select_transport(ZMK_TRANSPORT_BLE);
        break;
    case 't':
        zmk_endpoints_toggle_transport();
        break;
    }

    const char *reply = zmk_endpoints_selected().transport == ZMK_TRANSPORT_USB ? "output usb\n"
                                                                               : "output ble\n";
    while (*reply) {
        uart_poll_out(port, *reply++);
    }
}

static void received(const struct device *dev, void *user_data) {
    while (uart_irq_update(dev) && uart_irq_rx_ready(dev)) {
        uint8_t c;
        if (uart_fifo_read(dev, &c, 1) != 1) {
            break;
        }
        if (c == 'u' || c == 'b' || c == 't' || c == '?') {
            atomic_set(&command, c);
            k_work_submit(&work);
        }
    }
}

static int output_serial_init(void) {
    if (!device_is_ready(port)) {
        return -ENODEV;
    }
    k_work_init(&work, run);
    uart_irq_callback_user_data_set(port, received, NULL);
    uart_irq_rx_enable(port);
    return 0;
}

SYS_INIT(output_serial_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
