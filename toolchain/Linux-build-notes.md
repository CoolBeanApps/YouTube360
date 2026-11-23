# Linux native build notes

The delivered XEX was compiled on x86-64 Linux using Microsoft's Xbox 360
PowerPC compiler/linker through a patched Wibo loader. This is a real native
Xbox 360 binary. The build does not use a Windows desktop Jellyfin executable.

## Inputs

- Xbox 360 XDK: `bin/win32` with cl.exe, c1.dll, c1xx.dll, c2.dll, link.exe,
  imagexex.exe and their runtime DLLs; `include/xbox`, `lib/xbox`, and
  `TechPreview/Jul12Compiler/include/xbox`. SDK tools are external build inputs.
- Wibo source at https://github.com/freeqaz/wibo, commit
  `a127420b864d0007860c3dfca16e86b0c5b2e5cb`, with
  `toolchain/wibo-jellyfin360.patch` applied using `patch -p1`.
- An isolated copy of the SDK linker and its supporting DLLs. Build the Wibo
  source's `dll/mspdb/mspdb_dll.cpp` with its `mspdb.def` using 32-bit MinGW,
  and place the resulting open-source shim beside this isolated linker under
  both `mspdbXX.dll` and `mspdb100.dll`. The client build uses `/Z7` and
  `/PDB:NONE`; the shim supplies linker bookkeeping, not Xbox runtime APIs.
- Python 3 with `cryptography` installed for converting the SDK's development
  image to an unencrypted homebrew image.

Wibo was built in Release with LTO and liburing disabled, embedded Wine CRT
support enabled, and CMake fixture auto-building disabled. Its normal CMake,
Ninja, C++ compiler, Python/libclang, and mimalloc dependencies are still needed.
The pinned mimalloc checkout used was `69c5c5c402bf0414ff4a366697ecbd5c7578dc02`.
A source patch is provided; no proprietary SDK files or prebuilt Wibo are bundled.

## Build

The native-source tree in this package is already integrated. Keep src/ and
native-source/xbmc360/youtube360/ synchronized, then run:

```bash
python3 scripts/build.py \
  --xdk /absolute/path/to/XDK \
  --wibo /absolute/path/to/patched/wibo \
  --linker /absolute/path/to/isolated/link.exe --jobs 6
```

The driver compiles 1,843 source units across 22 projects, links the application,
runs imagexex and configures build/default.xex with its independent title ID.
build/build.json records source/resource hashes and hardware-test status.
Only Release is supported by this manifest-based Linux driver.

Build the linker shim statically to avoid host MinGW runtime dependencies:
`i686-w64-mingw32-g++ -shared -O2 -static -fno-exceptions -fno-rtti
-Wl,--kill-at mspdb_dll.cpp mspdb.def -o mspdbXX.dll`.
The DuktapeRuntime.cpp entry appends /O1 /Ob0 because /O2 compilation of that
large amalgamation crashes this compiler/loader combination. Its PowerPC
configuration uses big-endian layout and UTC local-time conversion.


## Compatibility changes

The Wibo patch fixes shared-heap ownership across linker threads, adds focused
FormatMessageW and volatile registry-value support, and allows this build to
opt into precommitting PAGE_READWRITE reservations with
`WIBO_PRECOMMIT_RW_RESERVATIONS=1`. The compiler otherwise expects Windows SEH
to grow a reserved buffer on access faults. That option is off by default and
is enabled only for build subprocesses. It is not a general SEH implementation.
Custom daylight-saving timezone conversion remains unsupported by the added
fixed-offset helper. Unknown operations still fail rather than pretending to
succeed. Focused heap/message/registry fixtures are included in the patch.

The prepared native tree also fixes C99-style MilkDrop evaluator files to use
the C++ frontend and gives libmicrohttpd's Xbox CRT callbacks the same writable
section attributes as the Xbox runtime initializer table.

`configure_xex.py` handles only this project's raw/basic development images.
It validates the input digest, removes development-image encryption, adds the
execution/title metadata and LAN socket flags, and updates the header digest.
It does not sign the executable for a stock console. Your console must already
be able to run unsigned homebrew.
