/* user_settings.h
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
 * Sample settings for wolfSSL and wolfSSH on ThreadX with NetX Duo. Build
 * both libraries and the application with WOLFSSL_USER_SETTINGS defined and
 * this file in the include path.
 *
 * The NetX and ThreadX headers have to see the same options here as in the
 * NetX and ThreadX builds. If those use nx_user.h and tx_user.h, define
 * NX_INCLUDE_USER_DEFINE_FILE and TX_INCLUDE_USER_DEFINE_FILE for these builds
 * too. Otherwise the socket structures differ and the I/O callbacks read the
 * wrong memory.
 *
 * Stack: start the thread that runs wolfSSH at 32 KB, then size it from the
 * high-water mark (tx_thread_stack_highest_ptr, with TX_ENABLE_STACK_CHECKING).
 * RSA and the post-quantum algorithms need the most.
 *
 * Heap: each session buffers up to DEFAULT_WINDOW_SZ for each channel, plus
 * the packets being built and read. malloc() must be safe to call from more
 * than one thread. To use a TX_BYTE_POOL instead, define XMALLOC_USER and
 * supply XMALLOC(), XFREE() and XREALLOC().
 *
 * Packet pool: sends and reception share the IP instance's default pool. Use
 * a payload that holds a full frame, 1536 bytes for Ethernet. Keep the sum of
 * the sockets' transmit queue depths well below the number of packets, with
 * nx_tcp_socket_transmit_configure(), or no packet is left to receive an ACK.
 */


#ifndef _THREADX_USER_SETTINGS_H_
#define _THREADX_USER_SETTINGS_H_


/* Platform */
#define THREADX
#define HAVE_NETX
#define WOLFSSH_NETX
#define SIZEOF_LONG_LONG 8

/* No filesystem. SFTP and SCP need one, or their own callbacks. */
#define NO_FILESYSTEM
#define NO_WOLFSSL_DIR
#define NO_WRITEV

/* No clock. To put the time in log messages, remove WOLFSSH_NO_TIMESTAMP and
 * either have a working time() and localtime_r(), or define both of these:
 *   #define WTIME(t)          my_time((t))
 *   #define WLOCALTIME(c,r)   (my_localtime((c),(r)) != NULL)
 */
#define WOLFSSH_NO_TIMESTAMP
#define NO_ASN_TIME

/* Random seed, required. Without one wolfSSH_new() returns NULL. Supply it
 * from the target's hardware RNG:
 *   #define CUSTOM_RAND_GENERATE_SEED my_seed
 *   int my_seed(unsigned char* output, unsigned int sz);
 */
#define HAVE_HASHDRBG

/* wolfSSL, with only what wolfSSH uses */
#define WOLFSSL_WOLFSSH
#define WOLFCRYPT_ONLY
#define WOLFSSL_SMALL_STACK
#define WOLFSSH_SMALL_STACK
#define NO_OLD_TLS
#define NO_PSK
#define NO_DSA
#define NO_RC4
#define NO_MD4
#define NO_MD5
#define NO_DES3

/* Public key: ECDSA and ECDH on P-256, and Curve25519 */
#define WOLFSSL_SP_MATH_ALL
#define HAVE_ECC
#define ECC_TIMING_RESISTANT
#define HAVE_CURVE25519
#define HAVE_ED25519
#define NO_RSA
#define NO_DH

/* Cipher and hash */
#define HAVE_AESGCM
#define WOLFSSL_AES_COUNTER
#define WOLFSSL_AES_DIRECT
#define GCM_SMALL
#define WOLFSSL_SHA512
#define WOLFSSL_SHA384

/* Debug logging, through printf() */
/* #define DEBUG_WOLFSSH */

#endif /* _THREADX_USER_SETTINGS_H_ */
