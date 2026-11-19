/*
 * quicktest-sample.c — sample test program for qnx-quicktest.
 *
 * Runs three small, real QNX tests and prints one line per test plus a
 * summary line that qnx-quicktest parses:
 *
 *   [TEST] <name> ... PASS (<detail>)
 *   [TEST] <name> ... FAIL (<detail>)
 *   [RESULT] <passed>/<total> tests passed
 *
 * Tests:
 *   1. msg_roundtrip — QNX native message passing (ChannelCreate +
 *      ConnectAttach + MsgSend/MsgReceive/MsgReply) between two threads.
 *   2. timer_accuracy — CLOCK_MONOTONIC timer; a 100 ms sleep must
 *      measure between 90 and 150 ms.
 *   3. shm_file_io — POSIX shared-memory file I/O (shm_open, write,
 *      read back, verify, shm_unlink) — real file I/O on a system with
 *      no disk, using /dev/shmem.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <unistd.h>
#include <pthread.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/neutrino.h>
#include <sys/netmgr.h>

static int g_passed = 0;
static int g_total = 0;

#define REPORT(name, ok, fmt, ...) do { \
    g_total++; \
    if (ok) g_passed++; \
    printf("[TEST] %-16s ... %s (" fmt ")\n", (name), (ok) ? "PASS" : "FAIL", ##__VA_ARGS__); \
    fflush(stdout); \
} while (0)

/* ------------------------------------------------------------------ */
/* Test 1: message-passing round-trip                                 */
/* ------------------------------------------------------------------ */

#define MSG_COUNT 1000

static int g_chid = -1;
static volatile int g_server_done = 0;

static void *msg_server(void *arg)
{
    (void)arg;
    char buf[64];
    int rcvid;
    int received = 0;

    while (received < MSG_COUNT) {
        rcvid = MsgReceive(g_chid, buf, sizeof(buf), NULL);
        if (rcvid == -1) {
            printf("[TEST] msg_roundtrip ... FAIL (MsgReceive: %s)\n",
                   strerror(errno));
            fflush(stdout);
            return NULL;
        }
        /* Echo the payload back. */
        if (MsgReply(rcvid, 0, buf, (size_t)strlen(buf) + 1) == -1) {
            printf("[TEST] msg_roundtrip ... FAIL (MsgReply: %s)\n",
                   strerror(errno));
            fflush(stdout);
            return NULL;
        }
        received++;
    }
    g_server_done = 1;
    return NULL;
}

static void test_msg_roundtrip(void)
{
    pthread_t server;
    int coid;
    char sendbuf[64];
    char replybuf[64];
    struct timespec t0, t1;
    int i, ok = 1;
    double us_per_msg;

    g_chid = ChannelCreate(0);
    if (g_chid == -1) {
        REPORT("msg_roundtrip", 0, "ChannelCreate: %s", strerror(errno));
        return;
    }
    if (pthread_create(&server, NULL, msg_server, NULL) != 0) {
        REPORT("msg_roundtrip", 0, "pthread_create: %s", strerror(errno));
        ChannelDestroy(g_chid);
        return;
    }

    coid = ConnectAttach(ND_LOCAL_NODE, 0, g_chid, _NTO_SIDE_CHANNEL, 0);
    if (coid == -1) {
        REPORT("msg_roundtrip", 0, "ConnectAttach: %s", strerror(errno));
        pthread_join(server, NULL);
        ChannelDestroy(g_chid);
        return;
    }

    clock_gettime(CLOCK_MONOTONIC, &t0);
    for (i = 0; i < MSG_COUNT; i++) {
        snprintf(sendbuf, sizeof(sendbuf), "ping-%d", i);
        if (MsgSend(coid, sendbuf, strlen(sendbuf) + 1,
                    replybuf, sizeof(replybuf)) == -1) {
            ok = 0;
            break;
        }
        if (strcmp(replybuf, sendbuf) != 0) {
            ok = 0;
            break;
        }
    }
    clock_gettime(CLOCK_MONOTONIC, &t1);
    pthread_join(server, NULL);
    ConnectDetach(coid);
    ChannelDestroy(g_chid);

    us_per_msg = ((t1.tv_sec - t0.tv_sec) * 1e6 +
                  (t1.tv_nsec - t0.tv_nsec) / 1e3) / MSG_COUNT;
    REPORT("msg_roundtrip", ok && g_server_done,
           "%d msgs, %.2f us/msg", MSG_COUNT, us_per_msg);
}

/* ------------------------------------------------------------------ */
/* Test 2: timer accuracy                                             */
/* ------------------------------------------------------------------ */

static void test_timer_accuracy(void)
{
    struct timespec req = { 0, 100 * 1000 * 1000 }; /* 100 ms */
    struct timespec t0, t1;
    long elapsed_ms;

    clock_gettime(CLOCK_MONOTONIC, &t0);
    nanosleep(&req, NULL);
    clock_gettime(CLOCK_MONOTONIC, &t1);

    elapsed_ms = (t1.tv_sec - t0.tv_sec) * 1000 +
                 (t1.tv_nsec - t0.tv_nsec) / 1000000;
    /* A 100 ms sleep must land between 90 and 150 ms. */
    REPORT("timer_accuracy", elapsed_ms >= 90 && elapsed_ms <= 150,
           "slept 100 ms, measured %ld ms", elapsed_ms);
}

/* ------------------------------------------------------------------ */
/* Test 3: shared-memory file I/O                                     */
/* ------------------------------------------------------------------ */

#define SHM_NAME "/quicktest-io"
#define SHM_SIZE 4096

static void test_shm_file_io(void)
{
    int fd;
    char *ptr;
    char expected[SHM_SIZE];
    int i, ok = 1;

    for (i = 0; i < SHM_SIZE; i++)
        expected[i] = (char)(i % 251);

    fd = shm_open(SHM_NAME, O_CREAT | O_RDWR, 0600);
    if (fd == -1) {
        REPORT("shm_file_io", 0, "shm_open: %s", strerror(errno));
        return;
    }
    if (ftruncate(fd, SHM_SIZE) == -1) {
        REPORT("shm_file_io", 0, "ftruncate: %s", strerror(errno));
        close(fd);
        shm_unlink(SHM_NAME);
        return;
    }
    ptr = mmap(NULL, SHM_SIZE, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (ptr == MAP_FAILED) {
        REPORT("shm_file_io", 0, "mmap: %s", strerror(errno));
        close(fd);
        shm_unlink(SHM_NAME);
        return;
    }
    memcpy(ptr, expected, SHM_SIZE);
    /* Read it back through a second mapping and compare. */
    {
        char *ptr2 = mmap(NULL, SHM_SIZE, PROT_READ, MAP_SHARED, fd, 0);
        if (ptr2 == MAP_FAILED) {
            ok = 0;
        } else {
            if (memcmp(ptr2, expected, SHM_SIZE) != 0)
                ok = 0;
            munmap(ptr2, SHM_SIZE);
        }
    }
    munmap(ptr, SHM_SIZE);
    close(fd);
    shm_unlink(SHM_NAME);
    REPORT("shm_file_io", ok, "%d bytes round-tripped via /dev/shmem", SHM_SIZE);
}

/* ------------------------------------------------------------------ */

int main(void)
{
    printf("qnx-quicktest sample: running 3 tests on QNX %s\n",
#ifdef __QNX__
           "8.0"
#else
           "(not QNX)"
#endif
          );
    fflush(stdout);

    test_msg_roundtrip();
    test_timer_accuracy();
    test_shm_file_io();

    printf("[RESULT] %d/%d tests passed\n", g_passed, g_total);
    fflush(stdout);
    return (g_passed == g_total) ? 0 : 1;
}
