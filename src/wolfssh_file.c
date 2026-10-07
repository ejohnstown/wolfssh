/* wolfssh_file.c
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
 * The platform independent piece of the wolfssh_file module: the
 * allocator, deallocator, and initializer for WOLFSSH_FILE. The file
 * functions themselves live in the per-platform backend file,
 * wolfssh_file_<backend>.c.
 */


#ifdef HAVE_CONFIG_H
    #include <config.h>
#endif

#include <wolfssh/wolfssh_file.h>
#include <wolfssh/port.h>
#include <wolfssh/error.h>
#include <wolfssh/internal.h>


WOLFSSH_FILE* wolfSSH_FILE_new(void* heap)
{
    WOLFSSH_FILE* f;

    f = (WOLFSSH_FILE*)WMALLOC(sizeof(WOLFSSH_FILE), heap, DYNTYPE_FILE);
    if (f != NULL) {
        wolfSSH_FILE_init(f, NULL);
        f->heap = heap;
    }

    return f;
}


void wolfSSH_FILE_delete(WOLFSSH_FILE* f)
{
    if (f != NULL) {
        void* heap = f->heap;

        WFREE(f, heap, DYNTYPE_FILE);
        WOLFSSH_UNUSED(heap);
    }
}


int wolfSSH_FILE_init(WOLFSSH_FILE* f, void* ctx)
{
    int ret = WS_BAD_ARGUMENT;

    if (f != NULL) {
        WMEMSET(f, 0, sizeof(WOLFSSH_FILE));
        f->ctx = ctx;
        ret = WS_SUCCESS;
    }

    return ret;
}
