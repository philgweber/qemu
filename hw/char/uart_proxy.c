#include "qemu/osdep.h"
#include "hw/core/sysbus.h"
#include "hw/core/irq.h"
#include "hw/core/registerfields.h"
#include "hw/core/qdev-properties.h"
#include "qapi/error.h"
#include "qemu/log.h"
#include "qemu/module.h"
#include "hw/char/uart_proxy.h"
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <string.h>


// Register offsets
#define REG_RBR_THR_DLL  0 // Receiver Buffer Register / Transmitter Holding Register / DLL
#define REG_IER_DLM 1 // Interrupt Enable Register / DLM
#define REG_IIR_FCR 2 // Interrupt ID Register / FIFO Control Register
#define REG_LCR 3 // Line Control Register
#define REG_MCR 4 // Modem Control Register
#define REG_LSR 5 // Line Status Register
#define REG_MSR 6 // Modem Status Register
#define REG_SCR 7 // Scratch Register

struct UartProxyState {
    SysBusDevice parent_obj;
    MemoryRegion mmio;
    qemu_irq irq;

    char *uart_path;
    int uart_fd;  /* File descriptor for uart-path */
    uint64_t base_addr;  /* Base address for pluggable placement */
    uint32_t mmio_size;  /* Size of MMIO region */
};

static uint64_t uart_proxy_read(void *opaque, hwaddr addr, unsigned size)
{
    UartProxyState *s = opaque;
    switch(addr) {
        case REG_RBR_THR_DLL:
            // Receiver Buffer Register read
            uint8_t byte = 0x00;

            /* Try to read data from UART file descriptor if available */
            if (s->uart_fd >= 0 ) {
                if(read(s->uart_fd, &byte, 1) > 0) {
                    //printf("UART Proxy Read byte: 0x%02x\n", byte);
                }
            }
            return byte;
        case REG_IER_DLM:
            // Interrupt Enable Register read
            printf("UART Proxy IER Read\n");
            return 0; // No interrupts enabled
        case REG_LCR:
            // Line Control Register read
            printf("UART Proxy LCR Read\n"); // Hard code LCR to 8N1
            return 0x03; // 8 bits, no parity, 1 stop bit
        case REG_LSR:
            // Line Status Register read
            uint8_t lsr_state = 0x60;

            int bytes = 0;
            if (ioctl(s->uart_fd, FIONREAD, &bytes) != 0) {
                //printf("UART Proxy ioctl FIONREAD failed: %s\n", strerror(errno));
            }

            if (bytes > 0) {
                lsr_state |= 0x01; // Data Ready
            } 

            return lsr_state; // Transmitter empty and idle
        default:
            printf("UART Proxy Read from unknown register 0x%lx\n", addr);
            return 0;
    }
}

static void uart_proxy_write(void *opaque, hwaddr addr, uint64_t val, unsigned size)
{
    UartProxyState *s = opaque;
    
    // Address is the offset to determine which register we are writing
    switch (addr) {
        case REG_RBR_THR_DLL:
            // Transmit Holding Register write
            printf("UART Proxy THR Write: 0x%02lx\n", val & 0xFF);
            /* Write byte to UART file descriptor if available */
            if (s->uart_fd >= 0) {
                uint8_t byte = val & 0xFF;
                ssize_t ret = write(s->uart_fd, &byte, 1);
                if (ret < 0) {
                    qemu_log_mask(LOG_GUEST_ERROR, "UART Proxy write error: %s\n", strerror(errno));
                }
            }
            break;
        case REG_IER_DLM:
            // Interrupt Enable Register write
            printf("UART Proxy IER Write: 0x%02lx\n", val & 0xFF);
            break;
        case REG_IIR_FCR:
            // FIFO Control Register write
            printf("UART Proxy FCR Write: 0x%02lx\n", val & 0xFF);
            // Reset the TX and RX FIFO pointers
            if (val & 0x02) {
                printf("UART Proxy RX FIFO Reset\n");
            }
            if (val & 0x04) {
                // Reset TX FIFO
                printf("UART Proxy TX FIFO Reset\n");
            }
            break;
        case REG_LCR:
            // Line Control Register write
            printf("UART Proxy LCR Write: 0x%02lx\n", val & 0xFF);
            break;
        // Handle other registers as needed
        default:
            printf("UART Proxy Write to unknown register 0x%lx: 0x%02lx\n", addr, val & 0xFF);
            break;
    }
}

static const MemoryRegionOps uart_proxy_mmio_ops = {
    .read = uart_proxy_read,
    .write = uart_proxy_write,
    .endianness = DEVICE_NATIVE_ENDIAN,
    .valid = {
        .min_access_size = 1,
        .max_access_size = 1,
    },
};

static void uart_proxy_init(Object *obj)
{
    printf("Called uart_proxy_init\n");

    UartProxyState *s = UART_PROXY_MMIO(obj);
    s->uart_fd = -1;  /* Initialize as invalid */
    s->mmio_size = 0x1000;  /* Standard UART register space */
    s->base_addr = 0;  /* Will be set by machine or platform */
}

static const Property uart_proxy_properties[] = {
    DEFINE_PROP_STRING("uart-path", UartProxyState, uart_path),
    DEFINE_PROP_UINT64("addr", UartProxyState, base_addr, 0),
    DEFINE_PROP_UINT32("mmio-size", UartProxyState, mmio_size, 0x1000),
};

/* uart-path is exposed via DEFINE_PROP_STRING in uart_proxy_properties */

static void uart_proxy_realize(DeviceState *dev, Error **errp)
{
    printf("Called uart_proxy_realize\n");
    UartProxyState *s = UART_PROXY_MMIO(dev);
    SysBusDevice *sbd = SYS_BUS_DEVICE(dev);

    /* Get uart-path from device property */
    if (s->uart_path) {
        printf("UART Proxy using uart-path: %s\n", s->uart_path);
        
        /* Open file handle to uart-path */
        s->uart_fd = open(s->uart_path, O_RDWR | O_NONBLOCK);
        if (s->uart_fd < 0) {
            error_setg(errp, "Failed to open UART path %s: %s", s->uart_path, strerror(errno));
            return;
        }
        printf("UART Proxy opened %s with fd=%d\n", s->uart_path, s->uart_fd);
    }

    /* Initialize IRQ */
    sysbus_init_irq(sbd, &s->irq);

    /* Initialize the MMIO region now that mmio_size may be configured */
    memory_region_init_io(&s->mmio, OBJECT(dev), &uart_proxy_mmio_ops, s,
                          TYPE_UART_PROXY_MMIO, s->mmio_size);
    sysbus_init_mmio(sbd, &s->mmio);

    /* Map MMIO at requested address when 'addr' property is present */
    if (s->base_addr) {
        printf("UART Proxy mapping MMIO at 0x%016llx, size=0x%zx\n",
               (unsigned long long)s->base_addr, (size_t)s->mmio_size);
        sysbus_mmio_map(sbd, 0, s->base_addr);
    }
}

static void uart_proxy_unrealize(DeviceState *dev)
{
    UartProxyState *s = UART_PROXY_MMIO(dev);
    
    /* Close UART file descriptor if open */
    if (s->uart_fd >= 0) {
        close(s->uart_fd);
        s->uart_fd = -1;
        printf("UART Proxy closed file descriptor\n");
    }
    
    /* Clean up allocated resources */
    g_free(s->uart_path);
    s->uart_path = NULL;
}

static void uart_proxy_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->realize = uart_proxy_realize;
    dc->unrealize = uart_proxy_unrealize;
    dc->desc = "MMIO UART proxy device";
    dc->user_creatable = true;  /* Allow creation via -device */
    dc->hotpluggable = true;    /* Allow hot-plugging */
    device_class_set_props(dc, uart_proxy_properties);
    object_class_property_set_description(klass, "uart-path",
        "Path to UART device or socket (e.g., /dev/ttyUSB0 or /tmp/uart.sock)");
}

static const TypeInfo uart_proxy_info = {
    .name = TYPE_UART_PROXY_MMIO,
    .parent = TYPE_SYS_BUS_DEVICE,
    .instance_size = sizeof(UartProxyState),
    .instance_init = uart_proxy_init,
    .class_init = uart_proxy_class_init,
    .abstract = false,
};

static void uart_proxy_register_types(void)
{
    type_register_static(&uart_proxy_info);
}

type_init(uart_proxy_register_types)