/* echoserver.h
 *
 * Copyright (C) 2014-2026 wolfSSL Inc.
 *
 * This file is part of wolfSSH.
 *
 * wolfSSH is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * wolfSSH is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with wolfSSH.  If not, see <http://www.gnu.org/licenses/>.
 */



#ifndef _THREADX_ECHOSERVER_H_
#define _THREADX_ECHOSERVER_H_

#ifdef WOLFSSL_USER_SETTINGS
    #include <wolfssl/wolfcrypt/settings.h>
#else
    #include <wolfssl/options.h>
#endif
#include <wolfssh/ssh.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Starts the echo server's thread. ip must have TCP enabled. Give the thread
 * a lower priority, so a higher number, than the IP thread. Can be called
 * from tx_application_define(). Call it once: there is one server.
 * Returns TX_SUCCESS or the ThreadX error. */
UINT EchoServerStart(NX_IP* ip, UINT port, UINT priority);

#ifdef __cplusplus
}
#endif

#endif /* _THREADX_ECHOSERVER_H_ */
