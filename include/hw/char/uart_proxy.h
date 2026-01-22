/*
 * UART proxy MMIO device type
 *
 * Copyright (C) 2026
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#ifndef HW_MISC_UART_PROXY_H
#define HW_MISC_UART_PROXY_H

#include "qom/object.h"

#define TYPE_UART_PROXY_MMIO "uart-proxy"
#define UART_PROXY_MMIO(obj) \
    OBJECT_CHECK(UartProxyState, (obj), TYPE_UART_PROXY_MMIO)
#define UART_PROXY_MMIO_CLASS(klass) \
    OBJECT_CLASS_CHECK(UartProxyClass, (klass), TYPE_UART_PROXY_MMIO)
#define UART_PROXY_MMIO_GET_CLASS(obj) \
    OBJECT_GET_CLASS(UartProxyClass, (obj), TYPE_UART_PROXY_MMIO)

typedef struct UartProxyState UartProxyState;
typedef struct UartProxyClass UartProxyClass;

#endif /* HW_MISC_UART_PROXY_H */
