# 飞夺泸定桥

《铁索·1935：飞夺泸定桥》的 Unreal Engine 工程，目标为 **Unreal Engine 5.9** 和 **PICO Space Pro**。项目把 Three.js 版本的首页背景、操作指南与战地地图入口整合进 Unreal HUD，并保留桥面关卡、交互逻辑和 PICO/OpenXR 输入配置。

## 打开工程

用 Unreal Engine 5.9 打开 `LudingBridge1935.uproject`。默认关卡为 `/Game/Maps/L_LudingBridge1935`。工程启用了 OpenXR、OpenXR Hand Tracking、PICOController 和 Enhanced Input 等插件；如果本机的 UE 安装没有这些插件，需要先安装相应版本的 PICO XR SDK/插件并启用它们。

Android 配置目标为 ARM64、Vulkan、ASTC，包名 `com.luding.bridge1935`。打包前请在 UE 中配置 Android SDK、NDK 和 JDK，并确认目标设备及插件版本与 UE 5.9 匹配。

## PICO 控制提示

首页可用右手 B 开始、左手 X 打开操作指南、左手菜单键打开战地地图；任务中按左手菜单键切换战地地图。左摇杆用于前后移动和左右换索，其余动作提示会显示在游戏内操作指南中。

## 提交内容

仓库包含 Unreal `Content/`、`Config/`、`Source/`、`Scripts/` 和 `Tests/`。为避免提交缓存和体积较大的原始导入素材，`Binaries/`、`DerivedDataCache/`、`Intermediate/`、`Saved/` 与 `ImportAssets/` 已忽略；已导入的游戏资源保存在 `Content/`。原始素材的授权说明见 `Licenses/`。

## 验证状态

本次仅整理源码仓库，**没有编译或打包**，也没有在 PICO Space Pro 头显上验证。实际安装、控制器映射、性能及画面效果仍需在目标设备上测试后确认。
