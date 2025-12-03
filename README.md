# Keystone Enclave Data Tampering POC

This repository provides a complete Proof of Concept (POC) for tampering with data inside a Keystone Enclave. The POC exploits CPU hotplug vulnerabilities to modify the content of a target array in an enclave application during runtime, focusing on a specific version of Keystone Enclave for reproducibility.

## Project Structure
| File/Directory                           | Description                                                                 |
|------------------------------------------|-----------------------------------------------------------------------------|
| `POC_loadable_kernel_modules`            | Pre-compiled PoC kernel module (ready for direct loading via `insmod`)      |
| `POC_source_code`                        | PoC source code and corresponding `Makefile` for kernel module compilation  |
| `keystone`                               | Keystone Enclave repository (pinned to commit with hash `88c49ee`)          |
| `Document of Odysseus-PoC.pdf`           | Detailed usage documentation for the PoC (including operation steps)        |

## Usage Note
All step-by-step tutorials for compiling, executing, and reproducing the PoC are provided in the `Document of Odysseus-PoC.pdf` file.
