<!--
 * @Author: error: error: git config user.name & please set dead value or install git && error: git config user.email & please set dead value or install git & please set dead value or install git
 * @Date: 2026-03-31 17:38:52
 * @LastEditors: error: error: git config user.name & please set dead value or install git && error: git config user.email & please set dead value or install git & please set dead value or install git
 * @LastEditTime: 2026-04-04 18:45:42
 * @FilePath: \factory_ipc\README.md
 * @Description: 这是默认设置,请设置`customMade`, 打开koroFileHeader查看配置 进行设置: https://github.com/OBKoro1/koro1FileHeader/wiki/%E9%85%8D%E7%BD%AE
-->
# RTSP 多路显示服务器

基于 Qt 和 FFmpeg 的多路 RTSP 视频流显示桌面应用程序。

## 功能特性

- 支持多路 RTSP 视频流同时显示
- 支持音频播放（可选）
- 自动扫描局域网RTSP服务（可配置子网）
- 可配置网格布局（1x1 到 4x4）
- 每路视频流独立控制
- **主/子码流切换功能**
- 设备信息管理和加密发送
- CSV设备表加载和管理

## RTSP URL格式

程序支持以下RTSP URL格式：
- 主码流：`rtsp://[设备IP]:9554/liveaudio/0`
- 子码流：`rtsp://[设备IP]:9554/liveaudio/1`

## 编译步骤

```bash
qmake RtspDisplayServer.pro
mingw32-make
```

## 运行时 DLL 配置

将 `ffmpeg\bin\` 目录下的所有 `.dll` 文件复制到可执行文件所在目录。

或运行：
```batch
copy_dlls.bat
```

## 使用说明

1. **设置子网**：在"子网"输入框中填写你的局域网子网段（如 192.168.31 或 192.168.1）
2. **设置布局**：选择行数和列数，点击"应用布局"
3. **扫描RTSP**：点击"扫描RTSP"自动发现局域网中的RTSP服务
4. **启用音频**：勾选"启用音频"复选框（可选）
5. **开始播放**：点击"全部开始"
6. **切换码流**：点击"切换子码流"按钮在主码流和子码流之间切换
7. **加载设备表**：点击"加载设备表"选择CSV文件
8. **加密发送**：点击"加密发送"按钮发送设备信息到设备端

## 推送 MP4 视频测试

1. 下载 mediamtx：https://github.com/bluenviron/mediamtx/releases
2. 运行 `mediamtx.exe`
3. 推送视频：
   ```bash
   ffmpeg -re -i video.mp4 -c:v libx264 -preset ultrafast -f rtsp rtsp://localhost:9554/liveaudio/0
   ```
4. 点击"扫描RTSP"自动发现



安装openssl
admin zhanxinyu01
