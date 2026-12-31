/* echoserver.c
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



/*
 * An SSH echo server on ThreadX and native NetX Duo sockets. It serves one
 * client at a time and sends back what it is sent. See README.md.
 *
 * This is a demonstration. The host key is a published test key and the
 * password is below. Replace both before putting it on a network.
 */


#ifdef HAVE_CONFIG_H
    #include <config.h>
#endif

#include "ide/THREADX/echoserver.h"

#include <stdio.h>
#include <string.h>

#ifndef ECHO_HOST_KEY
    /* The test keys are only there without a filesystem. */
    #ifndef NO_FILESYSTEM
        #define NO_FILESYSTEM
    #endif
    #include <wolfssh/certs_test.h>
    /* DER encoded, as an array */
    #define ECHO_HOST_KEY ecc_key_der_256_ssh
#endif

#ifndef ECHO_USER
    #define ECHO_USER "jill"
#endif
#ifndef ECHO_PASSWORD
    #define ECHO_PASSWORD "upthehill"
#endif

/* Thread stack, in bytes */
#ifndef ECHO_STACK_SZ
    #define ECHO_STACK_SZ (32 * 1024)
#endif

/* TCP receive window, in bytes */
#ifndef ECHO_WINDOW
    #define ECHO_WINDOW 8192
#endif

/* Packets that may wait on an ACK. Keep it well below the packet pool's size,
 * or there is no packet left to receive the ACK with. */
#ifndef ECHO_TX_DEPTH
    #define ECHO_TX_DEPTH 8
#endif

/* Seconds a client has to log in, and may then be idle. Without a limit, one
 * that vanished would hold the server for good. */
#ifndef ECHO_LOGIN_TIMEOUT
    #define ECHO_LOGIN_TIMEOUT 60
#endif
#ifndef ECHO_IDLE_TIMEOUT
    #define ECHO_IDLE_TIMEOUT 300
#endif

#define ECHO_SECONDS(n)  ((ULONG)(n) * NX_IP_PERIODIC_RATE)
#define ECHO_BUFFER_SZ   1024
#define ECHO_TX_RETRIES  10
#define ECHO_CTRL_C      0x03

static TX_THREAD echoThread;
static ULONG64 echoStack[ECHO_STACK_SZ / sizeof(ULONG64)];
static NX_TCP_SOCKET echoSocket;
static NX_IP* echoIp;
static UINT echoPort;


/* Compares without stopping at the first difference. */
static int IsSame(const byte* a, word32 aSz, const char* b, word32 bSz)
{
    word32 i;
    byte diff = 0;

    if (aSz != bSz)
        return 0;
    for (i = 0; i < aSz; i++)
        diff |= (byte)(a[i] ^ (byte)b[i]);
    return diff == 0;
}


static int EchoUserAuth(byte authType, WS_UserAuthData* authData, void* ctx)
{
    WOLFSSH_UNUSED(ctx);

    if (authType != WOLFSSH_USERAUTH_PASSWORD)
        return WOLFSSH_USERAUTH_FAILURE;

    if (!IsSame(authData->username, authData->usernameSz,
                ECHO_USER, (word32)sizeof(ECHO_USER) - 1)) {
        return WOLFSSH_USERAUTH_INVALID_USER;
    }
    if (!IsSame(authData->sf.password.password,
                authData->sf.password.passwordSz,
                ECHO_PASSWORD, (word32)sizeof(ECHO_PASSWORD) - 1)) {
        return WOLFSSH_USERAUTH_INVALID_PASSWORD;
    }

    return WOLFSSH_USERAUTH_SUCCESS;
}


/* Is ret a status to carry on from, rather than the end of the session? */
static int CanContinue(WOLFSSH* ssh, int ret)
{
    if (ret == WS_FATAL_ERROR || ret == WS_ERROR)
        ret = wolfSSH_get_error(ssh);

    return ret >= 0 || ret == WS_WANT_READ || ret == WS_WANT_WRITE ||
        ret == WS_REKEYING || ret == WS_WINDOW_FULL || ret == WS_CHAN_RXD;
}


static int IsExpired(ULONG start, ULONG limit)
{
    /* Unsigned, so this holds when the tick count wraps. */
    return tx_time_get() - start >= limit;
}


/* Sends all of buf. Returns 0 on success, -1 if the session is over. */
static int EchoSend(WOLFSSH* ssh, byte* buf, word32 sz)
{
    ULONG start = tx_time_get();
    word32 sent = 0;
    int ret;

    while (sent < sz) {
        ret = wolfSSH_stream_send(ssh, buf + sent, sz - sent);
        if (ret > 0) {
            sent += (word32)ret;
            start = tx_time_get();
            continue;
        }
        if (!CanContinue(ssh, ret) ||
                IsExpired(start, ECHO_SECONDS(ECHO_IDLE_TIMEOUT))) {
            return -1;
        }
        /* The client's window is full, a rekey is running, or output is
         * queued. The worker takes in what ends each of those. */
        ret = wolfSSH_worker(ssh, NULL);
        if (!CanContinue(ssh, ret))
            return -1;
    }
    return 0;
}


/* Echoes until the client leaves, sends a Ctrl-C, or goes quiet. */
static void EchoSession(WOLFSSH* ssh)
{
    static byte buf[ECHO_BUFFER_SZ];
    ULONG start = tx_time_get();
    int ret;

    for (;;) {
        ret = wolfSSH_stream_read(ssh, buf, sizeof(buf));
        if (ret > 0) {
            if (EchoSend(ssh, buf, (word32)ret) != 0)
                break;
            if (memchr(buf, ECHO_CTRL_C, (size_t)ret) != NULL)
                break;
            start = tx_time_get();
        }
        else if (!CanContinue(ssh, ret)) {
            break;
        }
        else if (IsExpired(start, ECHO_SECONDS(ECHO_IDLE_TIMEOUT))) {
            printf("echoserver: client is idle, closing\n");
            break;
        }

        /* Reading neither flushes a short send nor runs a rekey. */
        if (wolfSSH_OutputPending(ssh) || wolfSSH_RekeyPending(ssh)) {
            ret = wolfSSH_worker(ssh, NULL);
            if (!CanContinue(ssh, ret))
                break;
        }
    }
}


static void EchoClient(WOLFSSH_CTX* ctx)
{
    WOLFSSH* ssh;
    ULONG start = tx_time_get();
    int tries;
    int ret;

    ssh = wolfSSH_new(ctx);
    if (ssh == NULL) {
        printf("echoserver: wolfSSH_new failed. Is there a random seed?\n");
        return;
    }

    /* Each NetX call waits up to a second, so the time limits get checked. */
    ret = wolfSSH_SetIO_NetX(ssh, &echoSocket, ECHO_SECONDS(1));
    while (ret == WS_SUCCESS) {
        ret = wolfSSH_accept(ssh);
        if (ret == WS_SUCCESS)
            break;
        if (CanContinue(ssh, ret) &&
                !IsExpired(start, ECHO_SECONDS(ECHO_LOGIN_TIMEOUT))) {
            ret = WS_SUCCESS;
        }
    }

    if (ret == WS_SUCCESS) {
        printf("echoserver: client connected\n");
        EchoSession(ssh);
        for (tries = 0; tries < 5; tries++) {
            ret = wolfSSH_shutdown(ssh);
            if (ret == WS_SUCCESS || !CanContinue(ssh, ret))
                break;
        }
        printf("echoserver: client done\n");
    }
    else {
        printf("echoserver: login failed: %s\n",
                wolfSSH_get_error_name(ssh));
    }

    wolfSSH_free(ssh);
}


static void EchoServer(ULONG arg)
{
    WOLFSSH_CTX* ctx = NULL;
    UINT status;

    WOLFSSH_UNUSED(arg);

    if (wolfSSH_Init() != WS_SUCCESS) {
        printf("echoserver: wolfSSH_Init failed\n");
        return;
    }
    ctx = wolfSSH_CTX_new(WOLFSSH_ENDPOINT_SERVER, NULL);
    if (ctx == NULL || wolfSSH_CTX_UsePrivateKey_buffer(ctx, ECHO_HOST_KEY,
                (word32)sizeof(ECHO_HOST_KEY), WOLFSSH_FORMAT_ASN1)
            != WS_SUCCESS) {
        printf("echoserver: cannot set up the host key\n");
        wolfSSH_CTX_free(ctx);
        wolfSSH_Cleanup();
        return;
    }
    wolfSSH_SetUserAuth(ctx, EchoUserAuth);

    status = nx_tcp_socket_create(echoIp, &echoSocket, (CHAR*)"echoserver",
            NX_IP_NORMAL, NX_FRAGMENT_OKAY, NX_IP_TIME_TO_LIVE, ECHO_WINDOW,
            NX_NULL, NX_NULL);
    if (status == NX_SUCCESS) {
        status = nx_tcp_socket_transmit_configure(&echoSocket, ECHO_TX_DEPTH,
                NX_IP_PERIODIC_RATE, ECHO_TX_RETRIES, 0);
        if (status == NX_SUCCESS) {
            status = nx_tcp_server_socket_listen(echoIp, echoPort,
                    &echoSocket, 1, NX_NULL);
        }
        if (status == NX_SUCCESS)
            printf("echoserver: listening on port %u\n", echoPort);

        while (status == NX_SUCCESS) {
            /* Fails if a client gives up while connecting. Take the next. */
            if (nx_tcp_server_socket_accept(&echoSocket, NX_WAIT_FOREVER)
                    == NX_SUCCESS) {
                EchoClient(ctx);
            }

            nx_tcp_socket_disconnect(&echoSocket, ECHO_SECONDS(5));
            nx_tcp_server_socket_unaccept(&echoSocket);
            status = nx_tcp_server_socket_relisten(echoIp, echoPort,
                    &echoSocket);
            if (status == NX_CONNECTION_PENDING)
                status = NX_SUCCESS;    /* the next client is waiting */
        }
        nx_tcp_server_socket_unlisten(echoIp, echoPort);
        nx_tcp_socket_delete(&echoSocket);
    }

    printf("echoserver: stopped, NetX status 0x%x\n", status);
    wolfSSH_CTX_free(ctx);
    wolfSSH_Cleanup();
}


UINT EchoServerStart(NX_IP* ip, UINT port, UINT priority)
{
    echoIp = ip;
    echoPort = port;
    return tx_thread_create(&echoThread, (CHAR*)"echoserver", EchoServer, 0,
            echoStack, sizeof(echoStack), priority, priority,
            TX_NO_TIME_SLICE, TX_AUTO_START);
}
