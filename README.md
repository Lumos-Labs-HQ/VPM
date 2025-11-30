# VPM - Ultra-Fast Package Manager

A blazing-fast package manager written in C++ from scratch. Pure package management, no runtime.

## Build

```bash
g++ -std=c++17 -O3 -pthread vpm.cpp -o vpm
```

## Usage

```bash
./vpm install lodash express chalk  # Install multiple packages
./vpm i lodash                      # Short alias
./vpm i                             # Install from package.json
./vpm update                        # Update all dependencies
./vpm list                          # List installed packages
./vpm init                          # Create vpm.toml
```

## Performance

- **Parallel downloads**: All packages download simultaneously
- **Direct registry access**: No npm overhead
- **Optimized extraction**: Fast tar extraction
- **Minimal overhead**: Pure C++, compiled binary
- **Smart runtime**: Uses bun if available, falls back to node for postinstall scripts
- **No duplicates**: Skips already installed packages

## Features

- ⚡ Faster than npm/yarn (parallel by default)
- 🎯 Package manager only (no runtime)
- 📦 Works with npm registry
- 🔥 Multi-threaded downloads
- 💾 Installs to `node_modules/`
- 📝 Updates package.json automatically
- 🚀 Runs postinstall scripts with bun/node
- 📋 Supports vpm.toml config
- ♻️ Update command to refresh dependencies

## Benchmark

```bash
# Install 66 packages (lodash + express + dependencies)
vpm i lodash express  # ~25-45s (first install)
vpm i lodash express  # ~3s (already installed)
vpm update            # ~25s (force reinstall)

# Compare with npm
npm i lodash express  # ~60-90s
```

Optimized for speed with parallel downloads and minimal overhead.
