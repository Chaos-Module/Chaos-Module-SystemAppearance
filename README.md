# Chaos 系统美化

面向小米手环 10 Pro 3.101.043 和 4.103.053。0.8.1 使用具有 236 字节主题接口的配套 Core。页面使用 Chaos 共享组件，布局见 [P67 系统美化](https://www.figma.com/design/cZNPeF8Yc7roQqrffOHXr7/Chaos-Module?node-id=85-89)。

- 应用列表设置提供蜂窝视图、缩放同 RW6、排距同 RW6、内缩同 RW6。蜂窝与三项 RW6 开关互斥。测试 RW6 请先选择系统三列纯图标布局。蜂窝支持两轴拖动、松手惯性和长按编辑交接。
- 控制按钮可选官方、模糊、s541 同款按钮。三段选择条使用共享图形，未收录其他固件的图标。
- 模糊模式可选官方、实时模糊、静态背景、全透。首次安装默认关闭背景。实时模式默认每 500 ms 请求一次表盘缩略图，界面移动时暂停。开启后先返回表盘等待两秒，再查看各区域。静态背景保留首次成功采集的图像。
- 通知列表、启动器、控制中心、控制中心按钮、小部件和启动器按钮分别控制。启动器按钮与控制按钮样式同步。按钮先在缩略图做空间滤波，再在插值结果上调色。静态模式切换区域时保持原始采样。背景与按钮可独立采样和调色，共 21 个数值，支持分组恢复默认。BVP3 记录中第 6 个值对应按钮间隔，第 21 个值对应背景间隔。旧版 44 字节配置沿用共同的采样间隔。全透作用于已确认的页面根，原生不透明子卡片可能仍然可见。
- 配置优先使用本模块的私有记录。兼容 5、24、26、44 字节旧格式及 BVP1 到 BVP3，读取历史设置只补充缺失项。停用会移除自有图层并尝试恢复原生布局、按钮和背景，保留外部更新。

- 此版本在 0.7.0 基础上根据公开 SDK 和 Core 回归用例恢复。模块统一提供字体、桌面图标、应用图标和两个删除确认页，沿用原清单和用户资源。停用时由宿主恢复原生资源。
- 应用图标及页面来自 Chaos-Module-IconManagement 791f055。Chaos 自有素材原始来源为旧版 b2dcd6b9 的 supervisor/assets/dynamic-icon.frames 和 tools/app-icons 下的 dark-potato.png、dark-icon.png，按原项目 96×96 规格封装，经权利人授权使用。

## 来源与验证

[旧 Chaos b2dcd6b9](https://github.com/WenHuaYiYang/Chaos-Module/tree/b2dcd6b9315552d5becce52a2181cc322f8f9a51) 的自有代码经权利人确认可按 Apache-2.0 迁入。迁入范围包括 desktop_scale、honeycomb 的相机与几何、background_pixels 的分批任务、blur_params 的参数转换。四次横纵滤波使用本模块实现的滑动求和与边缘扩展。新宿主负责独立采样、校验、缓存、发布和回收。未使用 Corona 或 SysPatch 实现。

在 Core 中运行 `python tests/run_native_checks.py` 与 `python tests/run_appearance_checks.py <P67-AP> dist/p67-3.101.043/cube-intake`。后一项使用真实 ARM 模块和模拟的原生控件、屏幕、存储。面板层级、编辑回切、响应时间、真实显存与功耗需要在手环上验证。
