# wolfSSH on ThreadX and NetX Duo

This directory has what is needed to run wolfSSH on ThreadX over native NetX
Duo TCP sockets, without the BSD socket layer.

| File | Use |
|---|---|
| `user_settings.h` | Sample settings for wolfSSL and wolfSSH |
| `echoserver.c`, `echoserver.h` | Example SSH echo server |

It has been tested with NetX Duo 6.4.3 on the ThreadX Linux port, using NetX
Duo's simulated network driver. It has not been tested on hardware.

## Building for a target

1. Copy `user_settings.h` to your project and edit it. At the least, supply a
   random seed with `CUSTOM_RAND_GENERATE_SEED`. Without one `wolfSSH_new()`
   returns `NULL`.

2. Define `WOLFSSL_USER_SETTINGS` for the whole project. Put the directory that
   has your `user_settings.h`, the wolfSSL and wolfSSH root directories, and
   the ThreadX and NetX Duo headers in the include path.

3. Add these sources:
   - from wolfSSL, the files in `wolfcrypt/src`, less `evp.c`, `evp_pk.c`,
     `misc.c`, `asn_orig.c` and `asn_tsp.c`, which other files include, and
     less any assembly for other processors
   - from wolfSSH, `src/ssh.c`, `src/internal.c`, `src/io.c`, `src/log.c`,
     `src/port.c` and `src/ossh.c`
   - for the example, `ide/THREADX/echoserver.c`

4. **Use the same ThreadX and NetX Duo options everywhere.** If those libraries
   are built with `tx_user.h` and `nx_user.h`, define
   `TX_INCLUDE_USER_DEFINE_FILE` and `NX_INCLUDE_USER_DEFINE_FILE` for wolfSSL,
   wolfSSH and the application too. The options change the size of
   `NX_TCP_SOCKET` and `NX_IP`. With a mismatch everything compiles, and then
   reads the wrong memory.

## Running the echo server

Start it once the IP instance has TCP enabled. This can be done in
`tx_application_define()`:

```c
#include "ide/THREADX/echoserver.h"

nx_system_initialize();
nx_packet_pool_create(&pool, "pool", 1536, poolMemory, sizeof(poolMemory));
nx_ip_create(&ip, "ip", IP_ADDRESS(192, 168, 1, 10), 0xFFFFFF00UL, &pool,
        my_network_driver, ipStack, sizeof(ipStack), 1);
nx_arp_enable(&ip, arpMemory, sizeof(arpMemory));
nx_tcp_enable(&ip);

EchoServerStart(&ip, 22, 4);
```

Check the return values in real code. The last argument is the thread's
priority. Key exchange is slow on a small processor, so give the server a lower
priority, a higher number, than the IP thread. Then connect:

```
ssh jill@192.168.1.10
```

The password is `upthehill`. What you type is sent back. Ctrl-C ends the
session. The server takes one client at a time.

**The host key is a published test key, and the password is in the source.
Replace both before putting this on a network.** Define these for the build:

| Macro | Default | Meaning |
|---|---|---|
| `ECHO_HOST_KEY` | a test key | Array with the DER encoded host key |
| `ECHO_USER`, `ECHO_PASSWORD` | `jill`, `upthehill` | Login |
| `ECHO_STACK_SZ` | 32 KB | Thread stack |
| `ECHO_WINDOW` | 8192 | TCP receive window, in bytes |
| `ECHO_TX_DEPTH` | 8 | Packets that may wait on an ACK |
| `ECHO_LOGIN_TIMEOUT` | 60 | Seconds to log in |
| `ECHO_IDLE_TIMEOUT` | 300 | Seconds without data before closing |

## Using NetX sockets in your own code

Build with `WOLFSSH_NETX`, as the sample settings do. Connect or accept with
NetX, then hand the socket over in place of `wolfSSH_set_fd()`:

```c
ssh = wolfSSH_new(ctx);
wolfSSH_SetIO_NetX(ssh, &socket, NX_IP_PERIODIC_RATE);
```

The last argument is the wait, in ticks, for each NetX call:

- `NX_WAIT_FOREVER` blocks. `tx_thread_wait_abort()` gets the thread back.
- `NX_NO_WAIT` never blocks.
- Anything else waits that long. The example uses a second, so that it can
  check its own time limits.

When a wait ends with nothing done, the wolfSSH call fails and
`wolfSSH_get_error()` is `WS_WANT_READ` or `WS_WANT_WRITE`. Make the call
again. Reading does not send queued output or run a rekey, so call
`wolfSSH_worker()` while `wolfSSH_OutputPending()` or `wolfSSH_RekeyPending()`
is set. `EchoSession()` in the example shows this.

wolfSSH does not disconnect or delete the socket. Do that yourself, and do not
delete the packet pool before `wolfSSH_free()`, which can hold a packet.

### Sizing the packet pool

NetX receives into the IP instance's default packet pool, and wolfSSH sends
from it. Data that was sent holds its packets until it is acknowledged. If it
holds all of them, the acknowledgment cannot be received and the connection is
lost. For each socket, limit the packets it can hold:

```c
nx_tcp_socket_transmit_configure(&socket, 8, NX_IP_PERIODIC_RATE, 10, 0);
```

Keep the total for all sockets well below the number of packets in the pool. A
receive window's worth of packets per socket has to fit as well.

## What is not supported

- SFTP and SCP have no FileX port. The sample settings leave them out.
- The wolfSSH programs in `examples/` and `apps/` that use sockets do not build
  for NetX.

## Testing on Linux

`tests/netx.c` runs a client against its own server and against this example,
over a simulated network. With wolfSSL, ThreadX and NetX Duo built:

```
./configure --enable-netx CPPFLAGS="..." LDFLAGS="..." LIBS="-lnetxduo -lthreadx"
make
make check
```

`.github/workflows/threadx.yml` has every step, with the flags to use.
