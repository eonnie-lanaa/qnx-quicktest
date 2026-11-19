# Codelab: your first QNX app, tested in QEMU in one command

**What you will build:** a small C test program that runs on QNX 8.0 — and a
one-command loop (`qnx-quicktest`) that cross-compiles it, builds a bootable
QNX image, boots it in QEMU, and tells you whether the tests passed.

**Time:** about 30 minutes (most of it is the one-time host setup).
**You will learn:** how to cross-compile for QNX with `qcc`, how a minimal
QNX boot image (IFS) is put together with `mkifs`, and how to drive the
whole test loop from the Linux command line — no target hardware needed.

**Prerequisites:** a Linux x86_64 machine (this codelab was tested on
Ubuntu 24.04), about 10 GB of free disk, and an internet connection.

---

## Part 1 — Set up the host (one time)

### 1.1 Install QNX SDP 8.0

QNX SDP 8.0 is free for non-commercial use. Create a free myQNX account at
<https://www.qnx.com/getqnx>, deploy the free **QNX SDP 8.0** licence to your
account, then install the QNX Software Center and the SDP 8.0 baseline +
Linux host tools, following the official guide:

<https://www.qnx.com/developers/docs/8.0/com.qnx.doc.qnxsdp.quickstart/topic/install_host.html>

When you are done you should have a directory like `~/qnx800` containing
`qnxsdp-env.sh`. Check it:

```sh
ls ~/qnx800/qnxsdp-env.sh
source ~/qnx800/qnxsdp-env.sh
qcc -V
```

You should see the available targets, including `12.2.0,gcc_ntox86_64`
(the default) and `12.2.0,gcc_ntoaarch64le`.

> **If `qcc -V` fails with "You don't have a valid license for this
> product"** even though your licence shows as Activated in the QNX
> Software Center: the Software Center's licence store and the local
> licence file that `qcc` reads are two different stores. Fix it with the
> `qlicense` utility that ships with the host tools — no password needed:
>
> ```sh
> source ~/qnx800/qnxsdp-env.sh
> qlicense -addLicenseKey <your-20-character-license-key>
> qcc -V
> ```
>
> Find your licence key in the Software Center (`Manage License Keys`) or
> with `qnxsoftwarecenter_clt -syncLicenseKeys -listLicenseKeys`. After
> this step `qcc -V` works. (This exact problem and fix were hit while
> building this codelab.)

### 1.2 Install QEMU

```sh
sudo apt install qemu-system-x86
qemu-system-x86_64 --version
```

### 1.3 Prove the toolchain with a hello world

```sh
cat > /tmp/hello.c <<'EOF'
#include <stdio.h>
int main(void) { printf("hello from QNX\n"); return 0; }
EOF
source ~/qnx800/qnxsdp-env.sh
qcc -Vgcc_ntox86_64 -o /tmp/hello /tmp/hello.c
file /tmp/hello
```

`file` should report an `ELF 64-bit LSB pie executable, x86-64` with
interpreter `/usr/lib/ldqnx-64.so.2` — a real QNX binary, built on Linux.

---

## Part 2 — Get qnx-quicktest

```sh
git clone https://github.com/farhanstar89-glitch/qnx-quicktest.git
cd qnx-quicktest
chmod +x qnx-quicktest
./qnx-quicktest --version
```

No Python packages to install — the tool uses only the standard library.
It finds your SDP at `$QNX_SDP`, then `~/qnx800`, then `/opt/qnx800`
(or pass `--sdp PATH`), and finds QEMU in your `PATH` (or `--qemu PATH`).

---

## Part 3 — Run the sample project

```sh
./qnx-quicktest sample/
```

You should see something like this (the whole run takes a few seconds):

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

Exit code `0` means every test passed. The sample runs three real QNX
tests (see `sample/README.md`): a QNX message-passing round-trip, a
`CLOCK_MONOTONIC` timer check, and shared-memory file I/O.

Add `--verbose` to see the full serial log, including the QNX boot
messages:

```sh
./qnx-quicktest --verbose sample/
```

Add `--keep` to keep the build directory (binary, boot image, serial log)
for inspection:

```sh
./qnx-quicktest --keep sample/
```

---

## Part 4 — Write your own test

A test program is just a C program that prints one line per test and a
summary line:

```c
[TEST] <name> ... PASS (<detail>)
[TEST] <name> ... FAIL (<detail>)
[RESULT] <passed>/<total> tests passed
```

Make a copy of the sample and add a fourth test — for example, a thread
test:

```sh
cp -r sample mytest
cd mytest
```

Open `quicktest-sample.c` and add this test before the `main()` function,
then call it from `main()`:

```c
static void *thread_fn(void *arg)
{
    *(volatile int *)arg = 42;
    return NULL;
}

static void test_thread_runs(void)
{
    pthread_t th;
    volatile int value = 0;
    pthread_create(&th, NULL, thread_fn, (void *)&value);
    pthread_join(th, NULL);
    REPORT("thread_runs", value == 42, "worker set value to %d", value);
}
```

(And add `test_thread_runs();` to `main()`, after the other three calls.)

Run it:

```sh
cd ..
./qnx-quicktest mytest/
```

You should now see `4/4 tests passed`. Change the `42` to `43` in the
thread function, run it again, and watch the test fail — the tool exits
with code `1` and the `FAIL` line is shown:

```
  [TEST] thread_runs      ... FAIL (worker set value to 43)
  [RESULT] 3/4 tests passed
```

Revert the change and the run goes green again. That is the loop:
edit, `./qnx-quicktest mytest/`, read the report.

A single C file works too — no project directory needed:

```sh
./qnx-quicktest mytest.c
```

---

## Part 5 — How it works under the hood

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

Three details make the loop fast and reliable:

1. **Static linking.** The test binary is compiled with `-static`, so the
   boot image needs no shared libraries — just the startup, the kernel
   and your binary. The image is ~1.4 MB.
2. **Serial console.** The buildfile uses `startup-x86 -D 8250`, which
   puts the kernel console on the emulated 16550 UART (COM1). Everything
   the test program prints arrives on QEMU's serial port, so the tool
   captures it with `-serial file:serial.log`. No VGA, no disk, no
   networking.
3. **Stop on `[RESULT]`.** The tool polls the serial log and kills QEMU
   the moment the summary line appears — a passing run finishes in a few
   seconds, even without KVM (under TCG emulation).

The generated buildfile looks like this:

```
[virtual=x86_64,multiboot] boot = {
    startup-x86 -D 8250
    PATH=/proc/boot procnto-smp-instr
}

[+script] .script = {
    display_msg "qnx-quicktest: QNX 8.0 booted, running tests"
    /proc/boot/quicktest-sample
    display_msg "qnx-quicktest: test run finished"
}

quicktest-sample=/path/to/quicktest-sample
```

`mkifs` turns it into a multiboot image, and QEMU boots it with
`-kernel test.ifs` — no disk image required.

---

## Troubleshooting

| Symptom | Fix |
| ------- | --- |
| `qemu-system-x86_64 not found` | `sudo apt install qemu-system-x86`, or `--qemu PATH`. |
| `QNX SDP 8.0 not found` | Install the SDP, or `--sdp PATH` / `$QNX_SDP`. |
| `qcc` fails: "You don't have a valid license" | See the `qlicense` fix in Part 1.1. |
| `cross-compile failed` | The compiler output is printed — fix the C error and retry. |
| `no [RESULT] line appeared` (exit 4) | Your program hung or crashed before printing the summary. Run with `--verbose` and read the serial log; raise `--timeout` on slow hosts. |
| Tests fail only sometimes | Under TCG emulation timing jitters (e.g. the timer test measures 100–103 ms). Widen the tolerance in your test rather than the tool. |

## What next?

- Point the tool at your own project: a directory with a
  `quicktest.json` (`sources`, `binary`, `arch`, `timeout`) or a single
  `.c` file.
- Use the exit code in a script or CI: `qnx-quicktest mytest/ || exit 1`.
- The same pattern (mkifs + `-kernel` + serial) works for any QNX
  program, not just tests — replace the test binary with your app and
  you have a minimal QNX demo image.

*Built for the QNX Global Hackathon 2026 — Developer Tooling & Host Tools.
Source: <https://github.com/farhanstar89-glitch/qnx-quicktest>*
