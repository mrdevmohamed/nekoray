## 构建 wasla_core

### 目录结构

```
  | wasla
  |   go/cmd/*
  | sing-box-extra
  | sing-box
  | ......
```

### 常规构建

1. `bash libs/get_source.sh` （自动下载目录结构，自动 checkout commit）
2. `GOOS=windows GOARCH=amd64 bash libs/build_go.sh`
3. `GOOS=windows GOARCH=amd64 bash libs/build_extra_cores.sh` （可选：捆绑 pinned naiveproxy 外部核心二进制；NaïveProxy 不编译进 wasla_core）

具体支持的 GOOS 和 GOARCH 请看 `libs/build_go.sh`

非官方构建无需编译 `updater` `launcher`

### sing-box tags

具体使用的 tags 请看 `libs/build_go.sh`

### 外部核心与规则集

- **NaïveProxy 是外部核心**：`libs/build_extra_cores.sh` 下载 pinned 上游 naiveproxy 发布版 `v154.0.8037.49-5`（klzgrad/naiveproxy，SHA-256 校验），放到部署目录中与 wasla_core 并列；GUI 通过既有的 ExtraCore 机制启动它，未设置用户路径时回退到捆绑的二进制。默认路径为空，运行时不下载任何东西。
- **Hysteria2 已内置**：sing-box 1.14.7 原生支持（跳端口用 `server_ports`）；`forceExternal` 仅作为强制使用外部 hysteria2 二进制的覆盖选项。
- **规则集**：`libs/build_public_res.sh` 从 SagerNet sing-geoip / sing-geosite 的 `rule-set` 分支拉取本地二进制 `.srs` 文件（`geoip-cn.srs`、`geosite-cn.srs`、`geosite-category-ads-all.srs`）；旧的 `geoip.db` / `geosite.db` 已不再使用。`geoip.dat` / `geosite.dat` 仍保留，供 GUI 路由对话框使用。
