#include "qemu/osdep.h"
#include "qemu/module.h"
#include "qom/object.h"
#include "hw/sysbus.h"


#define PHYS_ADDR 0xfec20000
#define MAP_SIZE 4096UL

#define TYPE_PHYSMEMDEV "phys-mem"

struct PhysMemdev {
    SysBusDevice parent_obj;
    MemoryRegion iomem;
};
OBJECT_DECLARE_SIMPLE_TYPE(PhysMemdev, PHYSMEMDEV)

static uint64_t phys_iomem_read(void *opaque, hwaddr addr, unsigned len)
{
    uint64_t data = 0;
    int fd = open("/dev/mem", O_RDONLY | O_SYNC);
    if (fd != -1) {
        off_t offset = PHYS_ADDR + addr;
        ssize_t bytes_read = pread(fd, &data, 4, offset);
        if( bytes_read == 0 ) {
            printf("Failed to read /dev/mem\n");
        }
        close(fd);
    }
    return data;
}

static void phys_iomem_write(void *opaque, hwaddr addr, uint64_t val,                                                                                unsigned len)
{
    int fd = open("/dev/mem", O_WRONLY | O_SYNC);
    if (fd != -1) {
        off_t offset = PHYS_ADDR + addr;
        ssize_t bytes_out = pwrite(fd, &val, 4, offset);
        if(bytes_out == 0 ) {
            printf("Failed to write to /dev/mem\n");
        }
        close(fd);
    }
}

static const MemoryRegionOps phys_iomem_ops = {
    .read = phys_iomem_read,
    .write = phys_iomem_write,
    .endianness = DEVICE_LITTLE_ENDIAN,
    .valid.max_access_size = 4,
};

static void physmemdev_init(DeviceState *dev, Error **errp)
{
    PhysMemdev *s = PHYSMEMDEV(dev);                                                                            printf("Initializing Physical Memory device\n");
    memory_region_init_io(&s->iomem, OBJECT(s), &phys_iomem_ops, s, TYPE_PHYSMEMDEV, 0x1000);
    sysbus_init_mmio(SYS_BUS_DEVICE(dev), &s->iomem);
}

static void physmemdev_class_init(ObjectClass *klass, const void *data)
{
    DeviceClass *dc = DEVICE_CLASS(klass);
    dc->realize = physmemdev_init;
    dc->desc = "Physical Memory Driver";
}

static const TypeInfo physmemdev_types[] = {
    {
        .name           = TYPE_PHYSMEMDEV,
        .parent         = TYPE_SYS_BUS_DEVICE,
        .instance_size  = sizeof(PhysMemdev),
        .class_init     = physmemdev_class_init,
    },
};

DEFINE_TYPES(physmemdev_types)
