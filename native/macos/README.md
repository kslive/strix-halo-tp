# Paired model launcher for macOS

**[Home](../../README.md) · [Native tools](../README.md) · [Setup](../../docs/README.md) · [Models](../../MODELS.md) · [C++ & HIP](../../PATCHES.md) · [Experiments](../../LAB.md)**

[Objective-C++ source](launch.mm) · [Local checks](check.mjs) · [Reasoning options](../../experiments/effort/)

Four Apple silicon clients used this launcher with the paired profile. Each invocation resolves its own directory, reads a local configuration and hands control to the installed OMP executable with `execve`. The client does no network discovery. It never loads weights.

The launcher maps nine legacy selectors to their paired IDs, including old 1M suffixes. It leaves prompts, selectors after `--` and explicit options for other providers alone. It removes inherited provider variables from the child, keeps Git and other tool settings, and appends the local address to both proxy exception lists. IPv6 addresses are included with and without brackets.

## Build and test

On Apple silicon with the command line developer tools and Node.js installed, start at the repository root.

```bash
mkdir -p native/target
cd native/macos
clang++ -std=c++20 -fobjc-arc -O2 -Wall -Wextra -Werror -fvisibility=hidden -framework Foundation -mmacosx-version-min=14.0 -arch arm64 launch.mm -o ../target/station-omp
codesign --verify --strict ../target/station-omp
MS_BIN=../target/station-omp node check.mjs
```

The smoke test uses a disposable directory and a local stand-in for the command. It checks four address formats, 22 selectors per address, 15 environment prefixes and seven rejection cases. The installed command is also checked with `models station --no-extensions --json` on each client.

## Connect an existing paired profile

Place the executable alongside a user-owned `launch.json` in the client profile directory. Point `command` at the absolute path of your installed OMP executable. Replace the example address with the URL already used by your local provider.

```json
{
  "command": "/opt/homebrew/bin/omp",
  "baseUrl": "http://127.0.0.1:8099/v1"
}
```

Set the file mode to 0600. The profile must already have its own `home/.omp/agent/models.yml`, `home/.omp/agent/config.yml` and `runtime` directory. The launcher passes the profile paths with `PI_CODING_AGENT_DIR` and `PI_CONFIG_DIR`. The provider's existing configuration selects the URL. The launcher uses the address only for proxy exceptions. Run the new binary directly.

```bash
./station-omp models station --no-extensions --json
```

This change removes an interpreter from the client start path. It makes no claim about GPU decode speed.
