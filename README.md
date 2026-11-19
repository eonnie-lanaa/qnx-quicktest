# qnx-quicktest

**One command to cross-compile, boot and test a C program on QNX 8.0.**

```sh
qnx-quicktest sample/
```

```
qnx-quicktest 0.1.0: project sample (1 source file(s)), arch x86_64
  SDP: /home/hatch/qnx800
  QEMU: /usr/bin/qemu-system-x86_64
[1/4] cross-compiling with qcc ...
      built quicktest-sample (1156576 bytes, QNX x86-64 ELF)
[2/4] building boot image with mkifs ...
      built test.ifs (1409092 bytes)
[3/4] booting in QEMU (timeout 120s) ...
[4/4] done in 1.0s — serial log: /tmp/qnx-quicktest-xxxx/serial.log
  [TEST] msg_roundtrip    ... PASS (1000 msgs, 46.48 us/msg)
  [TEST] timer_accuracy   ... PASS (slept 100 ms, measured 103 ms)
  [TEST] shm_file_io      ... PASS (4096 bytes round-tripped via /dev/shmem)
  [RESULT] 3/3 tests passed
```

`qnx-quicktest` is a host CLI for QNX developers. The edit–build–boot–test
loop on QNX normally means: cross-compile by hand, build a boot image by
hand, start a target (or QEMU) by hand, find the serial output, and eyeball
whether the tests passed. This tool does all of it, and exits 0 only when
every test passes — so it drops straight into a script or CI job.

Built for the [QNX Global Hackathon 2026](https://qnx.devpost.com/)
(Developer Tooling & Host Tools). See [CODELAB.md](CODELAB.md) for the
step-by-step tutorial that takes you from a bare Linux host to your first
QNX app running in QEMU.

## What it does

1. **Cross-compiles** your C sources with `qcc` for the QNX x86_64 target
   (statically linked, so the boot image needs no shared libraries).
2. **Builds a minimal bootable QNX image** (IFS) with `mkifs` containing
   the test binary. The image is ~1.4 MB: `startup-x86`, `procnto`, your
   binary, nothing else.
3. **Boots the image in QEMU** (headless, serial console only) and
   captures the serial output.
4. **Parses the results.** Your test program prints one line per test and
   a summary line:
   ```
   [TEST] <name> ... PASS (<detail>)
   [TEST] <name> ... FAIL (<detail>)
   [RESULT] <passed>/<total> tests passed
   ```
   `qnx-quicktest` stops QEMU as soon as the `[RESULT]` line appears.
5. **Prints a report** and exits 0 if and only if every test passed.

## Install

Requirements:

- Linux x86_64 host.
- **QNX SDP 8.0** installed with a working (activated) licence. The tool
  looks for it at `$QNX_SDP`, then `~/qnx800`, then `/opt/qnx800`, or
  pass `--sdp PATH`. (The free non-commercial licence is enough.)
- **QEMU** (`qemu-system-x86_64`) — on Ubuntu: `sudo apt install qemu-system-x86`.
  Or pass `--qemu PATH`.

Then:

```sh
git clone https://github.com/farhanstar89-glitch/qnx-quicktest.git
cd qnx-quicktest
chmod +x qnx-quicktest
./qnx-quicktest sample/
```

No Python packages to install — the tool uses only the standard library.

## Usage

```sh
qnx-quicktest [options] <project-dir | source.c>
```

| Option | Meaning |
| ------ | ------- |
| `--timeout SECS` | Give up if no `[RESULT]` line appears (default 120). |
| `--memory MB` | RAM for the QEMU guest (default 256). |
| `--qemu PATH` | QEMU binary (default: first `qemu-system-x86_64` in `PATH`). |
| `--sdp PATH` | QNX SDP 8.0 directory (default: `$QNX_SDP`, else `~/qnx800`). |
| `--workdir DIR` | Build directory (default: a temp dir, removed after). |
| `--keep` | Keep the build directory and print its path. |
| `--verbose` | Print the full serial log after the run. |
| `--version` | Print the version. |

A project directory may contain a `quicktest.json`:

```json
{
  "binary": "quicktest-sample",
  "sources": ["quicktest-sample.c"],
  "arch": "x86_64",
  "timeout": 120
}
```

Without it, every `*.c` file in the directory is compiled together.
A single `.c` file can be passed directly.

### Exit codes

| Code | Meaning |
| ---- | ------- |
| 0 | All tests passed. |
| 1 | One or more tests failed. |
| 2 | Cross-compile failed (the compiler output is shown). |
| 3 | Boot image (`mkifs`) failed. |
| 4 | QEMU boot failed or timed out before any `[RESULT]` line. |
| 5 | Environment problem (missing SDP, `qcc`, `mkifs` or QEMU). |

## The sample project

`sample/quicktest-sample.c` runs three small, real QNX tests:

1. **msg_roundtrip** — QNX native message passing (`ChannelCreate`,
   `ConnectAttach`, `MsgSend`/`MsgReceive`/`MsgReply`) between two
   threads, 1000 messages, measuring microseconds per message.
2. **timer_accuracy** — `CLOCK_MONOTONIC` timer; a 100 ms `nanosleep`
   must measure between 90 and 150 ms.
3. **shm_file_io** — POSIX shared-memory file I/O (`shm_open`, write,
   read back, verify, `shm_unlink`) — real file I/O on a system with no
   disk, using `/dev/shmem`.

It is the worked example for the [codelab](CODELAB.md).

## How it works

```
your .c files
     │  qcc -Vgcc_ntox86_64 -static
     ▼
QNX x86-64 ELF ──► mkifs (buildfile: startup-x86 -D 8250 + procnto)
     │                 + your binary in /proc/boot
     ▼
test.ifs ──► QEMU -kernel test.ifs -serial file:serial.log -display none
     │                 (serial console, no VGA, no network)
     ▼
serial.log ──► parse [TEST]/[RESULT] lines ──► report + exit code
```

The boot image uses `startup-x86 -D 8250`, which puts the kernel console
on the emulated 16550 UART (COM1), so everything the test program prints
arrives on QEMU's serial port. No target hardware, no disk image, no
networking, no GUI — the whole loop is a few seconds on a normal laptop
(even without KVM, under TCG emulation).

## Limitations

- x86_64 only for now (the boot path is the QEMU `pc` machine with a
  multiboot image). `aarch64le` is not supported yet.
- Tests must print the `[TEST] ...` / `[RESULT] ...` lines and finish;
  a program that hangs will hit the timeout (exit 4).
- No networking inside the guest (QEMU runs with `-nic none`).

## Licence

MIT — see [LICENSE](LICENSE).
