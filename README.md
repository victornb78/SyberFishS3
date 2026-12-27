# 赛博鱼缸 · GY-521 完整源码

**入口是 `projects/MotionAquariumZeroEco/MotionAquariumZeroEco.ino`**。请选择微雪 ESP32-S3-Zero **N8R8**。完整解压后编译。相邻的 `MotionAquariumZero` 目录提供公共渲染器、传感器驱动、画面素材和网页基础代码。它自己的 .ino 是早期入口，不要选错。

本包保留项目源文件、生成好的 C++ 图像和页面头文件、分区、控制台、生成工具与测试。设备程序可以独立编译，不用先运行网页工具。桌面浏览器可以直接打开[体感鱼缸离线试玩](outputs/motion-zero-eco/index.html)，传感器、按键和热点由网页模拟。

## 1　断电接线

![Zero 与屏幕、GY-521 的接线图](wiring.png)

| 模块 | 模块针脚 | 微雪 Zero |
| --- | --- | --- |
| ST7789 | GND / VCC / BL | GND / 3V3 / 3V3 |
| ST7789 | SCL（SCK）/ SDA（MOSI） | GPIO4 / GPIO6 |
| ST7789 | RST（RES）/ DC / CS | GPIO5 / GPIO10 / GPIO7 |
| GY-521 | VCC / GND / AD0 | 3V3 / GND / GND |
| GY-521 | SDA / SCL | GPIO8 / GPIO9 |
| GY-521 | XDA / XCL / INT | 留空 |

仅适用于支持上述 3.3 V 供电和背光常亮接法的模块。3V3 与 GND 各自分三路。接线前拔掉 USB 并断开其他电源，检查裸线、焊点和绝缘，固定传感器及棱镜后再测试。若有异常发热、异响、异味或反复重启，先断电检查，不带电整理接线。

GY-521 元件面朝上，固定在底板上。当前 Eco 的 `TiltControl.h` 选用 `Motion::Mount::Turn180`。以实测方向为准，先不粘死。正对棱镜压低右边时，星光引鱼应往右，朝自己一侧压低时鱼应往画面下方游。若两轴刚好全反，断电后将模块在水平面转半圈，或将 `baseMount` 改为 `Motion::Mount::Standard` 后重新编译烧录。二选一。单轴反或轴互换要先检查安装方向。屏幕旋转只改变显示方向。

## 2　编译与上板

在本包根目录执行。开发板管理器使用乐鑫 ESP32 平台；若使用中国镜像，在现有索引中追加 [中国稳定版索引](https://git.espressif.com.cn/espressif/arduino-esp32/raw/branch/gh-pages/package_esp32_index_cn.json)，不要清除原有配置。只补装缺少的项目。

| 项目 | 验证环境与设置 |
| --- | --- |
| Arduino CLI | 1.6.0 |
| 核心 | esp32:esp32 4.0.0-cn，ESP32S3 Dev Module |
| CPU / Flash | 160 MHz，8 MB，QIO |
| PSRAM / 分区 | OPI PSRAM，Custom，使用入口旁的 partitions.csv |
| USB | Hardware CDC and JTAG，USB CDC On Boot 启用，关闭上传前全片擦除 |
| 显示库 | Adafruit ST7735 and ST7789 Library 1.12.0、Adafruit GFX Library 2.0.0、Adafruit BusIO 1.17.4 |

传感器通过 ESP32 核心的 Wire 直接读取。无须额外安装 MPU6050 库或 TFT_eSPI，不用改 User_Setup.h。用 Arduino IDE 时选好上表参数后打开 Eco 入口。若菜单中找不到对应选项，优先按以下方式使用 Arduino CLI。

下面的 PowerShell 命令只做编译和列出串口。Windows 建议解压到短英文路径，比如 `D:\GY521\`，也可以换成电脑上其他可写的盘。在含有 `FQBN.txt` 的文件夹内打开终端。若报 `ld.exe: cannot open output file` 且路径中的汉字变成乱码，让 AI 检查输出目录和写权限，将解压目录、编译缓存及输出目录都改到英文路径再试。

```powershell
$fqbn = (Get-Content -Raw -LiteralPath .\FQBN.txt).Trim()
arduino-cli compile --fqbn $fqbn --build-path .\build --output-dir .\out .\projects\MotionAquariumZeroEco
arduino-cli board list
```

确认编译成功后再上传。先备份原工程，核对选择的端口确实对应目标 N8R8。将下方 PORT 换为实际串口，关闭占用串口的程序。此操作会改写板上的程序和分区表，切换项目时原数据可能不再可用。

```powershell
arduino-cli upload --fqbn $fqbn --port PORT --input-dir .\out .\projects\MotionAquariumZeroEco
```

写入校验通过后，查看 115200 波特率的串口和实屏。上电后放平，约 1 秒完成静置校准。离线时自动重试。串口中的 I²C 地址通常是 0x68（AD0 接地），也会探测 0x69。芯片 ID 是另外一项，本程序接受读到的 0x68 和 0x70。红灯亮不能证明通信成功。

## 3　操作速查

- **开控制台**　运行中短按 BOOT，屏幕显示连接信息约 7.5 秒。按屏幕信息连接 MotionZero-XXXX，默认演示密码 12345678，访问 http://192.168.4.1/ 。保持连接，即使手机提示此网络不能上网。再次短按可以提前收起信息页。手机断开热点后约 45 秒无客户端才会关热点。演示密码是公开的，附近连入的人也能操作。
- **场景**　荧光鱼缸 → 符号鱼缸 → 像素小鱼 → 荧光鱼缸。先放平，再侧倾约 30°，满 2 秒右切下一缸、左切上一缸。一次只切一缸，放平再倾可继续切换。同侧连续超过 5 秒会打开热点。玩法里不切缸。
- **功能设置**　控制摇晃水面、海底海啸、睡眠模式和屏幕旋转。默认显示 90°，保存的角度优先。手动互动区有轻敲投喂、轻晃、海啸、漩涡、一键静置。若有按钮不可用，先退出玩法、确认对应功能已打开，并等当前动作结束。
- **体感**　放平后轻敲底座投喂，轻晃看水流，左右快速小幅交替晃动触发海啸。平放并同向转过整圈再多一点触发漩涡，单次停顿不超过 3 秒。若棱镜未固定或线缆会缠绕，在控制台点漩涡即可。空闲约 90 秒逐渐入睡，轻动可唤醒。
- **玩法**　星光引鱼吃满 5 颗星星后出现鲸鱼，掌心观星随倾斜观察海王星，星空沙漏让星尘流向低侧。先在星光引鱼里确认方向。
- **敲击排查**　控制台若显示离线，先断电查线。若显示校准中，保持静止。若已就绪，等鱼食和大动作结束再轻敲。固件的 0.14 g 是相邻三轴采样的变化量阈值，180 毫秒观察窗和 650 毫秒触发间隔还会影响判定。尽量在最终安装状态下逐一测试。

## 4　从哪里改

| 想改的内容 | 对应文件 |
| --- | --- |
| 屏幕脚位、Wi-Fi、主循环 | MotionAquariumZeroEco/MotionAquariumZeroEco.ino |
| 侧倾切换、热点计时与安装映射 | MotionAquariumZeroEco/PowerPolicy.h、TiltControl.h |
| 手动互动、显示方向、局部刷新 | MotionAquariumZeroEco/ManualEffects.h、DisplayRotation.h、PanelTransfer.h |
| 传感器接线、采样与敲击判定 | MotionAquariumZero/MotionSensor.h、Tap.h |
| 画面和动画 | MotionAquariumZero/AquariumEngine.h、ReefScene.h、SymbolTank.h、PixelLagoon.h、Water.h、Surf.h |
| 三个玩法 | MotionAquariumZero/StarGuide.h、Whale.h、Neptune.h、Hourglass.h |

上述目录均在 projects 下。网页新增按钮和旋转工具在 Eco 中的 manual.*、rotation.*。修改后用 Node.js 在包根目录执行，再重新编译 Arduino 工程。

```powershell
node projects/MotionAquariumZeroEco/tools/bundle.cjs
node projects/MotionAquariumZeroEco/tools/bundle.cjs --check
```

基础网页的源文件在 MotionAquariumZero 目录下，包括 console.html、console.css、Controller.js。若要重建基础页面，先准备 Zig、Node.js 和 sharp，在根目录依次执行以下命令。生成的 ConsolePage.h 已随包提供，正常编译无需此步骤。

```powershell
node projects/MotionAquariumZero/tools/wasm.cjs
node projects/MotionAquariumZero/tools/bundle.cjs
node projects/MotionAquariumZeroEco/tools/bundle.cjs
node projects/MotionAquariumZeroEco/tools/preview.cjs
```

各自的 tests/ 下有 C++17 模拟测试和浏览器测试，后者另需 Playwright 以及相应浏览器。firmware/CyberAquariumC3/ 只提供再生成海王星、卫星贴图时读取的素材，projects/ReefTapZero/ 只提供回归比对用的基准文件。它们都不是本期烧录入口。SHA256SUMS.txt 可用于核对文件完整性。
