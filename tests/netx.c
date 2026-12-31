/* netx.c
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
 * Runs a wolfSSH client and server over native NetX Duo sockets, in one
 * process. Two IP instances talk through NetX Duo's RAM network driver, so
 * this needs the ThreadX Linux port, or a target, but no network hardware.
 */


#ifdef HAVE_CONFIG_H
    #include <config.h>
#endif

#ifdef WOLFSSL_USER_SETTINGS
    #include <wolfssl/wolfcrypt/settings.h>
#else
    #include <wolfssl/options.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <tx_api.h>
#include <nx_api.h>

#include <wolfssh/ssh.h>
#include <wolfssh/internal.h>
#include "ide/THREADX/echoserver.h"

/* The key buffers are only there without a filesystem. This test never needs
 * one, so take them either way. */
#ifndef NO_FILESYSTEM
    #define NO_FILESYSTEM
#endif
#include <wolfssh/certs_test.h>

#define TEST_PORT        22
#define EXAMPLE_PORT     2222
#define TEST_STACK_SZ    (128 * 1024)
#define TEST_IP_STACK_SZ (16 * 1024)
#define TEST_ARP_SZ      1024
#define TEST_PACKET_SZ   1536
#define TEST_PACKETS     64
#define TEST_POOL_SZ     ((sizeof(NX_PACKET) + TEST_PACKET_SZ) * TEST_PACKETS)
#define TEST_CHUNK_SZ    8192
#define TEST_WINDOW      8192
#define TEST_TIMEOUT     (120 * NX_IP_PERIODIC_RATE)
#define TEST_NET_WAIT    (5 * NX_IP_PERIODIC_RATE)

static const char testUser[] = "netx";
static const char testPassword[] = "threadx";
static const char exampleUser[] = "jill";
static const char examplePassword[] = "upthehill";

typedef enum TestKind {
    TEST_ECHO,        /* handshake, then echo data, with a rekey half way */
    TEST_DISCONNECT,  /* server drops the TCP connection after handshake */
    TEST_ABORT,       /* a blocked client read is aborted */
    TEST_HELD,        /* client is freed holding a partly read packet */
    TEST_EXAMPLE,     /* echo with the server in ide/THREADX */
    TEST_EXAMPLE_AUTH /* that server turns away a bad password */
} TestKind;

typedef struct TestCase {
    const char* name;
    TestKind kind;
    ULONG wait;          /* NetX wait option for both sides */
    ULONG window;        /* TCP receive window for both sides */
    word32 total;        /* bytes to echo */
    UINT packetsLeft;    /* limit on the client's pool, 0 for all of it */
    int needPartial;     /* the case must see a partial send */
} TestCase;

static const TestCase testCases[] = {
    { "blocking echo and rekey", TEST_ECHO, NX_WAIT_FOREVER, TEST_WINDOW,
        128 * 1024, 0, 0 },
    { "non-blocking echo and rekey", TEST_ECHO, NX_NO_WAIT, TEST_WINDOW,
        128 * 1024, 0, 0 },
    { "timed wait echo and rekey", TEST_ECHO, 2, TEST_WINDOW,
        128 * 1024, 0, 0 },
    { "non-blocking, window under the MSS", TEST_ECHO, NX_NO_WAIT, 1000,
        32 * 1024, 0, 1 },
    { "blocking, window under the MSS", TEST_ECHO, NX_WAIT_FOREVER, 1000,
        32 * 1024, 0, 0 },
    { "non-blocking, small packet pool", TEST_ECHO, NX_NO_WAIT, TEST_WINDOW,
        64 * 1024, 6, 0 },
    { "peer drops the connection", TEST_DISCONNECT, NX_WAIT_FOREVER,
        TEST_WINDOW, 0, 0, 0 },
    { "aborted wait returns to the caller", TEST_ABORT, NX_WAIT_FOREVER,
        TEST_WINDOW, 0, 0, 0 },
    { "free with a packet held", TEST_HELD, NX_WAIT_FOREVER, TEST_WINDOW,
        0, 0, 0 },
    { "example server, echo and rekey", TEST_EXAMPLE, NX_WAIT_FOREVER,
        TEST_WINDOW, 64 * 1024, 0, 0 },
    { "example server, bad password", TEST_EXAMPLE_AUTH, NX_WAIT_FOREVER,
        TEST_WINDOW, 0, 0, 0 },
    { "example server, next client", TEST_EXAMPLE, NX_NO_WAIT,
        TEST_WINDOW, 64 * 1024, 0, 0 }
};
#define TEST_CASES (sizeof(testCases) / sizeof(testCases[0]))

static TX_THREAD clientThread;
static TX_THREAD serverThread;
static TX_SEMAPHORE serverGo;
static TX_SEMAPHORE serverReady;
static TX_SEMAPHORE serverDone;
static TX_SEMAPHORE clientClosed;
static TX_TIMER watchdog;
static TX_TIMER abortTimer;

static NX_PACKET_POOL clientPool;
static NX_PACKET_POOL serverPool;
static NX_IP clientIp;
static NX_IP serverIp;
static NX_TCP_SOCKET clientSocket;
static NX_TCP_SOCKET serverSocket;

/* ULONG64 arrays only for the alignment. */
static ULONG64 clientStack[TEST_STACK_SZ / sizeof(ULONG64)];
static ULONG64 serverStack[TEST_STACK_SZ / sizeof(ULONG64)];
static ULONG64 clientIpStack[TEST_IP_STACK_SZ / sizeof(ULONG64)];
static ULONG64 serverIpStack[TEST_IP_STACK_SZ / sizeof(ULONG64)];
static ULONG64 clientArp[TEST_ARP_SZ / sizeof(ULONG64)];
static ULONG64 serverArp[TEST_ARP_SZ / sizeof(ULONG64)];
static ULONG64 clientPoolMem[TEST_POOL_SZ / sizeof(ULONG64) + 1];
static ULONG64 serverPoolMem[TEST_POOL_SZ / sizeof(ULONG64) + 1];

static const TestCase* volatile curCase;
static volatile int serverResult;
static word32 partialSends;
static word32 blockedSends;

VOID _nx_ram_network_driver(NX_IP_DRIVER* driver);


#define CHECK(x) do {                                                         \
    if (!(x)) {                                                               \
        printf("  %s:%d: failed: %s\n", __FILE__, __LINE__, #x);              \
        ret = -1;                                                             \
        goto done;                                                            \
    }                                                                         \
} while (0)

#define CHECK_SETUP(x) do {                                                   \
    UINT status_ = (UINT)(x);                                                 \
    if (status_ != 0) {                                                       \
        printf("%s:%d: setup failed: %s: 0x%x\n", __FILE__, __LINE__, #x,     \
                status_);                                                     \
        exit(EXIT_FAILURE);                                                   \
    }                                                                         \
} while (0)


static void WatchdogExpired(ULONG arg)
{
    WOLFSSH_UNUSED(arg);
    printf("netx.test: timed out in \"%s\"\n",
            curCase != NULL ? curCase->name : "setup");
    fflush(stdout);
    _Exit(EXIT_FAILURE);
}


static void AbortClientWait(ULONG arg)
{
    WOLFSSH_UNUSED(arg);
    tx_thread_wait_abort(&clientThread);
}


/* The default send callback, counting what the test wants to have hit. */
static int CountingSend(WOLFSSH* ssh, void* data, word32 sz, void* ctx)
{
    ULONG mss = 0;
    int ret;

    nx_tcp_socket_mss_get(((WS_NetXCtx*)ctx)->socket, &mss);
    ret = wsNetXSend(ssh, data, sz, ctx);
    if (ret == WS_CBIO_ERR_WANT_WRITE)
        blockedSends++;
    else if (ret > 0 && (word32)ret < sz && (ULONG)ret < mss)
        partialSends++;

    return ret;
}


static int ServerUserAuth(byte authType, WS_UserAuthData* authData, void* ctx)
{
    WOLFSSH_UNUSED(ctx);
    if (authType != WOLFSSH_USERAUTH_PASSWORD)
        return WOLFSSH_USERAUTH_FAILURE;
    if (authData->sf.password.passwordSz != sizeof(testPassword) - 1 ||
            memcmp(authData->sf.password.password, testPassword,
                sizeof(testPassword) - 1) != 0) {
        return WOLFSSH_USERAUTH_INVALID_PASSWORD;
    }
    return WOLFSSH_USERAUTH_SUCCESS;
}


static int ClientUserAuth(byte authType, WS_UserAuthData* authData, void* ctx)
{
    WOLFSSH_UNUSED(ctx);
    if (authType != WOLFSSH_USERAUTH_PASSWORD)
        return WOLFSSH_USERAUTH_FAILURE;
    if (curCase->kind == TEST_EXAMPLE) {
        authData->sf.password.password = (const byte*)examplePassword;
        authData->sf.password.passwordSz = sizeof(examplePassword) - 1;
    }
    else {
        authData->sf.password.password = (const byte*)testPassword;
        authData->sf.password.passwordSz = sizeof(testPassword) - 1;
    }
    return WOLFSSH_USERAUTH_SUCCESS;
}


static int AcceptHostKey(const byte* key, word32 keySz, void* ctx)
{
    WOLFSSH_UNUSED(key);
    WOLFSSH_UNUSED(keySz);
    WOLFSSH_UNUSED(ctx);
    return 0;
}


/* Did the call stop only for want of I/O or a rekey? Waits a tick if so. */
static int ShouldRetry(WOLFSSH* ssh, int ret)
{
    int err = wolfSSH_get_error(ssh);

    if (ret == WS_WANT_READ || ret == WS_WANT_WRITE || ret == WS_REKEYING ||
            ret == WS_CHAN_RXD || err == WS_WANT_READ ||
            err == WS_WANT_WRITE || err == WS_REKEYING ||
            err == WS_CHAN_RXD) {
        if (curCase->wait != NX_WAIT_FOREVER)
            tx_thread_sleep(1);
        return 1;
    }
    return 0;
}


static word32 NextChunk(word32 left)
{
    return left < TEST_CHUNK_SZ ? left : TEST_CHUNK_SZ;
}


/* Drives what the stream calls leave to the application: the rest of a short
 * send, and a rekey in progress. */
static int Pump(WOLFSSH* ssh)
{
    int ret;

    if (wolfSSH_OutputPending(ssh) || wolfSSH_RekeyPending(ssh)) {
        ret = wolfSSH_worker(ssh, NULL);
        if (ret < 0 && !ShouldRetry(ssh, ret))
            return -1;
    }
    return 0;
}


static int SendAll(WOLFSSH* ssh, byte* buf, word32 sz)
{
    word32 sent = 0;
    int ret;

    while (sent < sz) {
        ret = wolfSSH_stream_send(ssh, buf + sent, sz - sent);
        if (ret > 0)
            sent += (word32)ret;
        else if (!ShouldRetry(ssh, ret))
            return -1;
        if (Pump(ssh) != 0)
            return -1;
    }
    return 0;
}


static int ReadAll(WOLFSSH* ssh, byte* buf, word32 sz)
{
    word32 got = 0;
    int ret;

    while (got < sz) {
        ret = wolfSSH_stream_read(ssh, buf + got, sz - got);
        if (ret > 0)
            got += (word32)ret;
        else if (!ShouldRetry(ssh, ret))
            return -1;
        if (Pump(ssh) != 0)
            return -1;
    }
    return 0;
}


static void Shutdown(WOLFSSH* ssh)
{
    int tries = 0;
    int ret;

    do {
        ret = wolfSSH_shutdown(ssh);
    } while (ret != WS_SUCCESS && tries++ < 20 && ShouldRetry(ssh, ret));
}


static int RunServer(const TestCase* tc)
{
    static byte buf[TEST_CHUNK_SZ];
    WOLFSSH_CTX* ctx = NULL;
    WOLFSSH* ssh = NULL;
    word32 done = 0;
    word32 sz;
    int ret = 0;
    int rc;

    ctx = wolfSSH_CTX_new(WOLFSSH_ENDPOINT_SERVER, NULL);
    CHECK(ctx != NULL);
    CHECK(wolfSSH_CTX_UsePrivateKey_buffer(ctx, ecc_key_der_256_ssh,
                sizeof(ecc_key_der_256_ssh), WOLFSSH_FORMAT_ASN1)
            == WS_SUCCESS);
    wolfSSH_SetUserAuth(ctx, ServerUserAuth);
    ssh = wolfSSH_new(ctx);
    CHECK(ssh != NULL);
    CHECK(wolfSSH_SetIO_NetX(ssh, &serverSocket, tc->wait) == WS_SUCCESS);

    tx_semaphore_put(&serverReady);
    CHECK(nx_tcp_server_socket_accept(&serverSocket, TEST_NET_WAIT)
            == NX_SUCCESS);

    do {
        rc = wolfSSH_accept(ssh);
    } while (rc != WS_SUCCESS && ShouldRetry(ssh, rc));

    if (tc->kind == TEST_HELD) {
        /* The client leaves after our version string. */
        CHECK(rc != WS_SUCCESS);
        goto done;
    }
    CHECK(rc == WS_SUCCESS);

    if (tc->kind == TEST_ECHO) {
        while (done < tc->total) {
            sz = NextChunk(tc->total - done);
            CHECK(ReadAll(ssh, buf, sz) == 0);
            CHECK(SendAll(ssh, buf, sz) == 0);
            done += sz;
        }
        Shutdown(ssh);
    }
    else if (tc->kind == TEST_ABORT) {
        /* Stay quiet, and connected, while the client's read is aborted. */
        tx_semaphore_get(&clientClosed, TEST_TIMEOUT);
    }

done:
    if (ret != 0)
        tx_semaphore_put(&serverReady);
    nx_tcp_socket_disconnect(&serverSocket,
            tc->kind == TEST_DISCONNECT ? NX_NO_WAIT : NX_IP_PERIODIC_RATE);
    if (ssh != NULL)
        wolfSSH_free(ssh);
    if (ctx != NULL)
        wolfSSH_CTX_free(ctx);
    return ret;
}


static void ServerEntry(ULONG arg)
{
    WOLFSSH_UNUSED(arg);

    for (;;) {
        tx_semaphore_get(&serverGo, TX_WAIT_FOREVER);
        CHECK_SETUP(nx_tcp_socket_create(&serverIp, &serverSocket,
                    (CHAR*)"server", NX_IP_NORMAL, NX_FRAGMENT_OKAY,
                    NX_IP_TIME_TO_LIVE, curCase->window, NX_NULL, NX_NULL));
        CHECK_SETUP(nx_tcp_server_socket_listen(&serverIp, TEST_PORT,
                    &serverSocket, 1, NX_NULL));
        serverResult = RunServer(curCase);
        nx_tcp_server_socket_unaccept(&serverSocket);
        nx_tcp_server_socket_unlisten(&serverIp, TEST_PORT);
        CHECK_SETUP(nx_tcp_socket_delete(&serverSocket));
        tx_semaphore_put(&serverDone);
    }
}


static int ClientEcho(WOLFSSH* ssh, const TestCase* tc)
{
    static byte out[TEST_CHUNK_SZ];
    static byte in[TEST_CHUNK_SZ];
    byte oldKey[sizeof(ssh->keys.encKey)];
    word32 done = 0;
    word32 sz;
    word32 i;
    int rekeyed = 0;
    int ret = 0;

    memcpy(oldKey, ssh->keys.encKey, sizeof(oldKey));
    while (done < tc->total) {
        sz = NextChunk(tc->total - done);
        /* Never repeats on a segment or chunk boundary, so that lost and
         * resent bytes show. SSH's MAC would also catch them. Printable, as
         * the example server stops on a Ctrl-C. */
        for (i = 0; i < sz; i++) {
            out[i] = (byte)('0' +
                    (((done + i) * 31 + ((done + i) >> 8)) & 0x3F));
        }

        if (!rekeyed && done >= tc->total / 2) {
            rekeyed = wolfSSH_TriggerKeyExchange(ssh);
            CHECK(rekeyed == WS_SUCCESS || ShouldRetry(ssh, rekeyed));
            rekeyed = 1;
        }
        CHECK(SendAll(ssh, out, sz) == 0);
        CHECK(ReadAll(ssh, in, sz) == 0);
        CHECK(memcmp(in, out, sz) == 0);
        done += sz;
    }
    CHECK(rekeyed);
    CHECK(memcmp(oldKey, ssh->keys.encKey, sizeof(oldKey)) != 0);

done:
    return ret;
}


static int IsExample(const TestCase* tc)
{
    return tc->kind == TEST_EXAMPLE || tc->kind == TEST_EXAMPLE_AUTH;
}


static int RunClient(const TestCase* tc)
{
    WOLFSSH_CTX* ctx = NULL;
    WOLFSSH* ssh = NULL;
    byte buf[4];
    int ret = 0;
    int rc;

    ctx = wolfSSH_CTX_new(WOLFSSH_ENDPOINT_CLIENT, NULL);
    CHECK(ctx != NULL);
    ssh = wolfSSH_new(ctx);
    CHECK(ssh != NULL);

    /* No socket yet, and an fd means nothing to the NetX callbacks. */
    CHECK(wsNetXRecv(ssh, buf, 1, wolfSSH_GetIOReadCtx(ssh))
            == WS_CBIO_ERR_GENERAL);
    CHECK(wsNetXSend(ssh, buf, 1, wolfSSH_GetIOWriteCtx(ssh))
            == WS_CBIO_ERR_GENERAL);
    CHECK(wolfSSH_set_fd(ssh, 1) == WS_BAD_ARGUMENT);
    CHECK(wolfSSH_SetIO_NetX(NULL, &clientSocket, 0) == WS_BAD_ARGUMENT);
    CHECK(wolfSSH_SetIO_NetX(ssh, NULL, 0) == WS_BAD_ARGUMENT);

    wolfSSH_SetIOSend(ctx, CountingSend);
    wolfSSH_SetUserAuth(ctx, ClientUserAuth);
    wolfSSH_CTX_SetPublicKeyCheck(ctx, AcceptHostKey);
    CHECK(wolfSSH_SetUsername(ssh,
                IsExample(tc) ? exampleUser : testUser) == WS_SUCCESS);
    CHECK(wolfSSH_SetIO_NetX(ssh, &clientSocket, tc->wait) == WS_SUCCESS);

    CHECK(nx_tcp_client_socket_connect(&clientSocket,
                IP_ADDRESS(10, 0, 0, 2),
                IsExample(tc) ? EXAMPLE_PORT : TEST_PORT, TEST_NET_WAIT)
            == NX_SUCCESS);

    if (tc->kind == TEST_HELD) {
        CHECK(wsNetXRecv(ssh, buf, 1, wolfSSH_GetIOReadCtx(ssh)) == 1);
        CHECK(buf[0] == 'S');
        CHECK(ssh->nxCtx.packet != NULL);
        CHECK(wsNetXRecv(ssh, buf, 3, wolfSSH_GetIOReadCtx(ssh)) == 3);
        CHECK(memcmp(buf, "SH-", 3) == 0);
        goto done;
    }

    do {
        rc = wolfSSH_connect(ssh);
    } while (rc != WS_SUCCESS && ShouldRetry(ssh, rc));
    if (tc->kind == TEST_EXAMPLE_AUTH) {
        CHECK(rc != WS_SUCCESS);
        goto done;
    }
    CHECK(rc == WS_SUCCESS);

    if (tc->kind == TEST_ECHO || tc->kind == TEST_EXAMPLE) {
        CHECK(ClientEcho(ssh, tc) == 0);
        Shutdown(ssh);
    }
    else if (tc->kind == TEST_DISCONNECT) {
        rc = wolfSSH_stream_read(ssh, buf, sizeof(buf));
        CHECK(rc < 0);
        CHECK(wolfSSH_get_error(ssh) == WS_SOCKET_ERROR_E);
        CHECK(ssh->isClosed);
    }
    else {
        CHECK(tx_timer_change(&abortTimer, 20, 0) == TX_SUCCESS);
        CHECK(tx_timer_activate(&abortTimer) == TX_SUCCESS);
        rc = wolfSSH_stream_read(ssh, buf, sizeof(buf));
        CHECK(rc < 0);
        CHECK(wolfSSH_get_error(ssh) == WS_WANT_READ);
    }

done:
    tx_timer_deactivate(&abortTimer);
    nx_tcp_socket_disconnect(&clientSocket, NX_IP_PERIODIC_RATE);
    if (tc->kind == TEST_ABORT)
        tx_semaphore_put(&clientClosed);
    if (ssh != NULL)
        wolfSSH_free(ssh);
    if (ctx != NULL)
        wolfSSH_CTX_free(ctx);
    return ret;
}


/* Every packet must come home once a case is over. Late ACKs can hold a few
 * for a moment. */
static int PoolsAreFull(void)
{
    int tries;

    for (tries = 0; tries < 2 * (int)NX_IP_PERIODIC_RATE; tries++) {
        if (clientPool.nx_packet_pool_available ==
                    clientPool.nx_packet_pool_total &&
                serverPool.nx_packet_pool_available ==
                    serverPool.nx_packet_pool_total) {
            return 1;
        }
        tx_thread_sleep(1);
    }
    printf("  leaked packets: client %lu, server %lu\n",
            (unsigned long)(clientPool.nx_packet_pool_total -
                clientPool.nx_packet_pool_available),
            (unsigned long)(serverPool.nx_packet_pool_total -
                serverPool.nx_packet_pool_available));
    return 0;
}


static int RunCase(const TestCase* tc)
{
    static NX_PACKET* taken[TEST_PACKETS];
    UINT takenCount = 0;
    int ret;

    curCase = tc;
    partialSends = 0;
    blockedSends = 0;

    CHECK_SETUP(nx_tcp_socket_create(&clientIp, &clientSocket,
                (CHAR*)"client", NX_IP_NORMAL, NX_FRAGMENT_OKAY,
                NX_IP_TIME_TO_LIVE, tc->window, NX_NULL, NX_NULL));
    CHECK_SETUP(nx_tcp_client_socket_bind(&clientSocket, NX_ANY_PORT,
                TEST_NET_WAIT));
    serverResult = 0;
    if (!IsExample(tc)) {
        tx_semaphore_put(&serverGo);
        tx_semaphore_get(&serverReady, TX_WAIT_FOREVER);
    }

    if (tc->packetsLeft != 0) {
        /* Unacknowledged data must not take the whole pool, or there is no
         * packet left to receive the ACK that would free it. */
        CHECK_SETUP(nx_tcp_socket_transmit_configure(&clientSocket,
                    tc->packetsLeft / 2, NX_IP_PERIODIC_RATE, 10, 0));
        while (clientPool.nx_packet_pool_available > tc->packetsLeft) {
            CHECK_SETUP(nx_packet_allocate(&clientPool, &taken[takenCount],
                        NX_TCP_PACKET, NX_NO_WAIT));
            takenCount++;
        }
    }

    ret = RunClient(tc);

    while (takenCount > 0)
        nx_packet_release(taken[--takenCount]);
    if (!IsExample(tc))
        tx_semaphore_get(&serverDone, TX_WAIT_FOREVER);
    nx_tcp_client_socket_unbind(&clientSocket);
    CHECK_SETUP(nx_tcp_socket_delete(&clientSocket));

    CHECK(ret == 0);
    CHECK(serverResult == 0);
    CHECK(PoolsAreFull());
    CHECK(!tc->needPartial || partialSends > 0);

done:
    printf("%s: %s (partial sends %u, blocked sends %u)\n",
            ret == 0 ? "PASS" : "FAIL", tc->name, partialSends, blockedSends);
    fflush(stdout);
    return ret;
}


static void ClientEntry(ULONG arg)
{
    ULONG status;
    word32 i;
    int failed = 0;

    WOLFSSH_UNUSED(arg);

    CHECK_SETUP(nx_ip_status_check(&clientIp, NX_IP_INITIALIZE_DONE, &status,
                TEST_NET_WAIT));
    CHECK_SETUP(nx_ip_status_check(&serverIp, NX_IP_INITIALIZE_DONE, &status,
                TEST_NET_WAIT));
    CHECK_SETUP(wolfSSH_Init());

    for (i = 0; i < TEST_CASES; i++) {
        if (RunCase(&testCases[i]) != 0)
            failed++;
    }

    wolfSSH_Cleanup();
    printf("netx.test: %d of %u failed\n", failed, (word32)TEST_CASES);
    fflush(stdout);
    exit(failed ? EXIT_FAILURE : EXIT_SUCCESS);
}


static void CreateIp(NX_IP* ip, NX_PACKET_POOL* pool, ULONG address,
        ULONG64* poolMem, ULONG64* stack, ULONG64* arp)
{
    CHECK_SETUP(nx_packet_pool_create(pool, (CHAR*)"pool", TEST_PACKET_SZ,
                poolMem, TEST_POOL_SZ));
    CHECK_SETUP(nx_ip_create(ip, (CHAR*)"ip", address, 0xFFFFFF00UL, pool,
                _nx_ram_network_driver, stack, TEST_IP_STACK_SZ, 1));
    CHECK_SETUP(nx_arp_enable(ip, arp, TEST_ARP_SZ));
    CHECK_SETUP(nx_tcp_enable(ip));
}


/* A shared ThreadX library calls this, so -fvisibility=hidden must not hide
 * it. */
#if defined(__GNUC__)
__attribute__((visibility("default")))
#endif
void tx_application_define(void* unusedMemory)
{
    WOLFSSH_UNUSED(unusedMemory);

    nx_system_initialize();
    CreateIp(&clientIp, &clientPool, IP_ADDRESS(10, 0, 0, 1), clientPoolMem,
            clientIpStack, clientArp);
    CreateIp(&serverIp, &serverPool, IP_ADDRESS(10, 0, 0, 2), serverPoolMem,
            serverIpStack, serverArp);

    CHECK_SETUP(tx_semaphore_create(&serverGo, (CHAR*)"go", 0));
    CHECK_SETUP(tx_semaphore_create(&serverReady, (CHAR*)"ready", 0));
    CHECK_SETUP(tx_semaphore_create(&serverDone, (CHAR*)"done", 0));
    CHECK_SETUP(tx_semaphore_create(&clientClosed, (CHAR*)"closed", 0));
    CHECK_SETUP(tx_timer_create(&watchdog, (CHAR*)"watchdog",
                WatchdogExpired, 0, TEST_TIMEOUT, 0, TX_AUTO_ACTIVATE));
    CHECK_SETUP(tx_timer_create(&abortTimer, (CHAR*)"abort",
                AbortClientWait, 0, 20, 0, TX_NO_ACTIVATE));

    /* Below the IP threads, which run at 1, and sharing with each other. */
    CHECK_SETUP(tx_thread_create(&serverThread, (CHAR*)"server", ServerEntry,
                0, serverStack, TEST_STACK_SZ, 4, 4, 1, TX_AUTO_START));
    CHECK_SETUP(tx_thread_create(&clientThread, (CHAR*)"client", ClientEntry,
                0, clientStack, TEST_STACK_SZ, 4, 4, 1, TX_AUTO_START));
    CHECK_SETUP(EchoServerStart(&serverIp, EXAMPLE_PORT, 4));
}


int main(void)
{
    tx_kernel_enter();
    return EXIT_FAILURE;
}
