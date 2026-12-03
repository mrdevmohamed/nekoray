# NekoRay (Faseela-maintained fork)

Qt-based cross-platform GUI proxy configuration manager (backend: sing-box).
Supports Windows / Linux.

> **Fork status:** this repository is a maintained fork of
> [MatsuriDayo/nekoray](https://github.com/MatsuriDayo/nekoray) `4.0.1`
> (2024-12-12). Upstream is archived and no longer maintained
> ("不再维护，自寻替代品" — "no longer maintained, find an alternative").
> This fork exists to keep the client buildable and usable for
> [Faseela](https://github.com/mrdevmohamed/faseela).
> Current phase is foundation work (CI, release workflow, build docs) —
> the application code itself is still upstream `4.0.1` unchanged.
> See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) for the current state
> and build instructions.

## Download

Prebuilt binaries are published under this repository's
[Releases](https://github.com/mrdevmohamed/nekoray/releases) as portable
archives — no installer. Download, extract, and run.

The current release (`v1.0.0`) is a rebuild of upstream `4.0.1`
with the fixed CI/release workflow. Available assets:

- `nekoray-4.0.1-2024-12-12-linux-x64.AppImage`
- `nekoray-4.0.1-2024-12-12-debian-x64.deb`
- `nekoray-4.0.1-2024-12-12-linux64.zip`
- `nekoray-4.0.1-2024-12-12-windows64.zip`

Do **not** use the upstream MatsuriDayo releases or download badges:
upstream is unmaintained since December 2024.

## Proxy protocols

- SOCKS (4/4a/5)
- HTTP(S)
- Shadowsocks
- VMess
- VLESS
- Trojan
- TUIC (sing-box)
- NaïveProxy (custom core)
- Hysteria2 (custom core or sing-box)
- Custom Outbound
- Custom Config
- Custom Core

## Subscription

- Raw: some widely used formats (like Shadowsocks, Clash and v2rayN)

## Run

- [Run flags](docs/RunFlags.md)
- [Linux run guide](docs/Run_Linux.md)
- Windows: if a DLL is missing on launch, install the
  [Microsoft C++ Redistributable](https://aka.ms/vs/17/release/vc_redist.x64.exe).

## Build

See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) for the supported build
(and its limits). Quick Qt 6 smoke build on Ubuntu 24.04:

```sh
sudo apt-get install cmake ninja-build g++ qt6-base-dev qt6-svg-dev qt6-tools-dev qt6-tools-dev-tools
cmake -S . -B build -G Ninja -DQT_VERSION_MAJOR=6 -DNKR_NO_EXTERNAL=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

`NKR_NO_EXTERNAL=ON` disables optional integrations (gRPC/protobuf,
yaml-cpp, ZXing, QHotkey) — it is a smoke build, not the full release
configuration. Full build docs: [docs/Build_Linux.md](docs/Build_Linux.md),
[docs/Build_Windows.md](docs/Build_Windows.md),
[docs/Build_Core.md](docs/Build_Core.md).

## Faseela

Faseela ships Nekoray as an optional networking package
(`recipes/networking/nekoray` in
[mrdevmohamed/faseela-repo](https://github.com/mrdevmohamed/faseela-repo)).
That recipe currently repacks the upstream AppImage as a transitional
measure until this fork publishes its own complete Linux bundle.

## Donations

This fork does not accept donations. The donation addresses in the old
README belonged to the upstream author and have been removed.

## Credits

Upstream project and original authors:
[MatsuriDayo/nekoray](https://github.com/MatsuriDayo/nekoray).

Core:

- [v2fly/v2ray-core](https://github.com/v2fly/v2ray-core) (< 3.10)
- [MatsuriDayo/Matsuri](https://github.com/MatsuriDayo/Matsuri) (< 3.10)
- [MatsuriDayo/v2ray-core](https://github.com/MatsuriDayo/v2ray-core) (< 3.10)
- [XTLS/Xray-core](https://github.com/XTLS/Xray-core) (3.10 <= version <= 3.26)
- [MatsuriDayo/Xray-core](https://github.com/MatsuriDayo/Xray-core) (3.10 <= version <= 3.26)
- [SagerNet/sing-box](https://github.com/SagerNet/sing-box)
- [MatsuriDayo/sing-box-extra](https://github.com/MatsuriDayo/sing-box-extra)

GUI:

- [Qv2ray](https://github.com/Qv2ray/Qv2ray)
- [Qt](https://www.qt.io/)
- [protobuf](https://github.com/protocolbuffers/protobuf)
- [yaml-cpp](https://github.com/jbeder/yaml-cpp)
- [zxing-cpp](https://github.com/nu-book/zxing-cpp)
- [QHotkey](https://github.com/Skycoder42/QHotkey)
- [AppImageKit](https://github.com/AppImage/AppImageKit)

## License

[GNU General Public License v3.0](LICENSE)
