# Odysseus-PoC

Proof of Concept for the **Odysseus vulnerability** in RISC-V Trusted Execution
Environments (TEEs), released as the companion repository of our ICCD 2026 paper.

> **Odysseus Vulnerability on RISC-V Trusted Execution Environment: Attack and Defence**
> Qi Zhu, Siyu Tang, Hao Lan, Ziang Zhou, Jie Deng, Donghui Hou, Wei Yan, Xiaochun Ye
> *2026 IEEE International Conference on Computer Design (ICCD)*

<!-- TODO: add the arXiv/DOI link once available. -->

## Overview

The Odysseus vulnerability breaks the memory isolation of PMP-based RISC-V TEEs
(e.g. [Keystone](https://github.com/keystone-enclave/keystone)) by exploiting the
CPU hotplug path. Hot-removing a hart drops its hart-local PMP configuration, and
re-adding the hart does not restore the enclave's protection, so a malicious OS
can read and modify enclave memory at runtime.

This repository provides the three loadable kernel modules that trigger, exploit,
and trace the vulnerability against a specific Keystone build.

## Repository Layout

| Path                            | Description                                                         |
|---------------------------------|---------------------------------------------------------------------|
| `POC_source_code/`              | Kernel-module sources and `Makefile`                                |
| `POC_loadable_kernel_modules/`  | Pre-compiled `.ko` modules (load directly with `insmod`)            |
| `victim/`                       | Victim enclave program (modified Keystone `hello` example)          |
| `keystone/`                     | Keystone framework, pinned to commit `88c49ee` (git submodule)      |
| `Document of Odysseus-PoC.pdf`  | Step-by-step usage and reproduction guide                           |

## Kernel Modules

| Module          | Function                                                                   |
|-----------------|----------------------------------------------------------------------------|
| `close_hart.ko` | Hot-remove / re-add a target CPU (`remove_cpu` / `add_cpu`).               |
| `modify_data.ko`| Scan a physical memory range and overwrite a target string.                |
| `trace_mem.ko`  | Trace the enclave-create `ioctl` and log field changes via a kprobe.       |

## Requirements

- A RISC-V platform (hardware or QEMU) with CPU hotplug support
- [Keystone enclave framework](https://github.com/keystone-enclave/keystone) at commit `88c49ee`
- Linux kernel `6.1.32` (as produced by the Keystone buildroot), configured with
  the following options (see `Document of Odysseus-PoC.pdf` for the exact
  menuconfig paths):
  - Kprobes (`CONFIG_KPROBES`)
  - Module unloading and forced module unloading (`CONFIG_MODULE_UNLOAD`, `CONFIG_MODULE_FORCE_UNLOAD`)
  - Include all symbols in kallsyms (`CONFIG_KALLSYMS_ALL`)
  - Symmetric Multi-Processing and CPU hotplug (`CONFIG_SMP`, `CONFIG_HOTPLUG_CPU`)
- `riscv64-unknown-linux-gnu-` cross-compilation toolchain

## Building

1. Clone with the Keystone submodule:
   ```sh
   git clone --recursive https://github.com/Labman0001/Odysseus-PoC.git
   ```
2. Point `KDIR` in `POC_source_code/Makefile` at the Keystone buildroot Linux tree:
   ```make
   KDIR ?= /path/to/your/keystone/buildroot.build/build/linux-6.1.32
   ```
3. Build the modules:
   ```sh
   cd POC_source_code
   make
   ```
   The compiled `.ko` files are collected into `POC_source_code/ko_output/`.

## Victim enclave

The attack targets a modified Keystone `hello` example provided in `victim/`.
Its enclave (`victim/eapp/victim.c`) blocks on `getchar()` and holds a
`char data[100] = "Goodbye!"` buffer, which the attacker overwrites with
`modify_data.ko`.

To build it inside the Keystone tree:

1. Copy the example and register it in the examples CMake build:
   ```sh
   cp -r victim <keystone>/examples/victim
   # add the line `add_subdirectory(victim)` to <keystone>/examples/CMakeLists.txt
   ```
2. Rebuild Keystone. The packaged binary `victim.ke` is produced; this
   `victim.ke` corresponds to the `hello.ke` referenced in
   `Document of Odysseus-PoC.pdf`.

## Reproduction

The full, step-by-step reproduction procedure (module loading, parameter
selection, and the enclave attack flow) is described in
`Document of Odysseus-PoC.pdf`.

## Disclaimer

This repository is released for **research and educational purposes only**. The
modules run with kernel privileges and demonstrate a vulnerability on systems you
own or are explicitly authorized to test. Do not use them against any system
without permission.

## Citation

```bibtex
@inproceedings{zhu2026odysseus,
  title     = {Odysseus Vulnerability on {RISC-V} Trusted Execution Environment: Attack and Defence},
  author    = {Qi Zhu and Siyu Tang and Hao Lan and Ziang Zhou and Jie Deng and Donghui Hou and Wei Yan and Xiaochun Ye},
  booktitle = {2026 IEEE International Conference on Computer Design (ICCD)},
  year      = {2026},
  note      = {To appear}
}
```

## License

Released under the [MIT License](LICENSE). Copyright © 2026 Qi Zhu, Siyu Tang,
Hao Lan, Ziang Zhou, Jie Deng, Donghui Hou, Wei Yan, Xiaochun Ye.
