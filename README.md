# VPM - Minimal C++ Package Manager

A lightweight package manager written in C++, similar to npm, pip, or cargo.

## Build

```bash
g++ -std=c++17 vpm.cpp -o vpm
```

Or with CMake:
```bash
cmake . && make
```

## Usage

```bash
./vpm init              # Initialize new project
./vpm install <package> # Install a package
./vpm list              # List installed packages
```

## Project Structure

- `vpm.json` - Package manifest (like package.json, Cargo.toml)
- `vpm_modules/` - Installed packages directory (like node_modules)
