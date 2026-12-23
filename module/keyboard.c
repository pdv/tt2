// One directly connected USB boot keyboard. ASF owns enumeration and VBUS.
#include "conf_usb_host.h"
#include "usb_protocol_hid.h"
#include "engine.h"
#include <string.h>

static uint8_t interface;
static usb_ep_t endpoint;
static uint8_t packet[64] COMPILER_WORD_ALIGNED;
static uint8_t packet_size;
static uint8_t previous[6];
static volatile bool connected;

// Single producer (USB IRQ), single consumer (main). Leave one slot empty.
static volatile uint8_t queue[32];
static volatile uint8_t head, tail;

bool keyboard_connected(void) { return connected; }

uint8_t keyboard_read(void) {
    irqflags_t flags = cpu_irq_save();
    uint8_t key = 0;
    if (tail != head) {
        key = queue[tail];
        tail = (tail + 1) % sizeof queue;
    }
    cpu_irq_restore(flags);
    return key;
}

uhc_enum_status_t keyboard_install(uhc_device_t *dev) {
    uint8_t *p = (uint8_t *)dev->conf_desc;
    unsigned remaining = le16_to_cpu(dev->conf_desc->wTotalLength);
    bool match = false;
    while (remaining >= 2 && p[0] >= 2 && p[0] <= remaining) {
        if (p[1] == USB_DT_INTERFACE) {
            const usb_iface_desc_t *iface = (const usb_iface_desc_t *)p;
            match = p[0] >= sizeof *iface && iface->bAlternateSetting == 0 &&
                    iface->bInterfaceClass == HID_CLASS &&
                    iface->bInterfaceSubClass == HID_SUB_CLASS_BOOT &&
                    iface->bInterfaceProtocol == HID_PROTOCOL_KEYBOARD;
            if (match) interface = iface->bInterfaceNumber;
        } else if (match && p[1] == USB_DT_ENDPOINT &&
                   p[0] >= sizeof(usb_ep_desc_t)) {
            usb_ep_desc_t *ep = (usb_ep_desc_t *)p;
            unsigned size = le16_to_cpu(ep->wMaxPacketSize);
            if ((ep->bEndpointAddress & USB_EP_DIR_IN) &&
                (ep->bmAttributes & USB_EP_TYPE_MASK) == USB_EP_TYPE_INTERRUPT &&
                size >= 8 && size <= sizeof packet) {
                if (!uhd_ep_alloc(dev->address, ep)) return UHC_ENUM_HARDWARE_LIMIT;
                endpoint = ep->bEndpointAddress;
                packet_size = size;
                return UHC_ENUM_SUCCESS;
            }
        }
        remaining -= p[0];
        p += p[0];
    }
    return UHC_ENUM_UNSUPPORTED;
}

static void listen(usb_add_t address);

static void received(usb_add_t address, usb_ep_t ep, uhd_trans_status_t status,
                     iram_size_t length) {
    if (!connected || status == UHD_TRANS_DISCONNECT ||
        status == UHD_TRANS_ABORTED || status == UHD_TRANS_STALL) {
        connected = false;
        return;
    }
    if (status == UHD_TRANS_NOERROR && length == 8) {
        uint8_t keys[6];
        unsigned count = tt2_keys(previous, packet, keys);
        for (unsigned i = 0; i < count; ++i) {
            uint8_t next = (head + 1) % sizeof queue;
            if (next == tail) break;
            queue[head] = keys[i];
            head = next;
        }
    }
    listen(address);
}

static void listen(usb_add_t address) {
    connected = uhd_ep_run(address, endpoint, true, packet, packet_size, 0, received);
}

static void protocol_set(usb_add_t address, uhd_trans_status_t status,
                         uint16_t length) {
    if (status == UHD_TRANS_NOERROR) listen(address);
}

void keyboard_enable(uhc_device_t *dev) {
    // SET_PROTOCOL(0) selects the fixed eight-byte boot format.
    usb_setup_req_t request = {
        .bmRequestType = USB_REQ_TYPE_CLASS | USB_REQ_RECIP_INTERFACE | USB_REQ_DIR_OUT,
        .bRequest = USB_REQ_HID_SET_PROTOCOL,
        .wIndex = interface
    };
    uhd_setup_request(dev->address, &request, NULL, 0, NULL, protocol_set);
}

void keyboard_uninstall(uhc_device_t *dev) {
    connected = false;
    head = tail = 0;
    memset(previous, 0, sizeof previous);
}
