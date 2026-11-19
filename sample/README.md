# quicktest-sample

Sample test program for qnx-quicktest: three small, real QNX tests in one
C file (`quicktest-sample.c`):

1. **msg_roundtrip** — QNX native message passing (`ChannelCreate`,
   `ConnectAttach`, `MsgSend`/`MsgReceive`/`MsgReply`) between two threads,
   1000 messages, measures microseconds per message.
2. **timer_accuracy** — `CLOCK_MONOTONIC` timer; a 100 ms `nanosleep`
   must measure between 90 and 150 ms.
3. **shm_file_io** — POSIX shared-memory file I/O (`shm_open`, write,
   read back, verify, `shm_unlink`) — real file I/O on a system with no
   disk, using `/dev/shmem`.

Run it with:

```sh
../qnx-quicktest sample/
```

The program prints one `[TEST] ... PASS/FAIL` line per test and a
`[RESULT] n/n tests passed` summary line, which qnx-quicktest parses.
