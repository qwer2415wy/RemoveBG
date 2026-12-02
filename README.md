# RemoveBG

Windows 視窗去背小工具：選一個正在執行的視窗，把指定顏色變成透明，並可置頂、滑鼠穿透。

## 功能

- 列出目前可見的頂層視窗，一鍵選取
- **色鍵透明**：指定顏色（預設黑色）變透明，用於錄影／直播疊加
- **吸管取色**：直接點螢幕上的位置取色
- 視窗置頂、點擊穿透
- ImGui（DirectX 11）介面

## 建置

需求：Windows、Visual Studio 2022（C++ 桌面開發）。

1. 開啟 `RemoveBG.sln`
2. 選擇 `x64` / `Release`，建置即可

## 技術

C++17、Win32 API（Layered Window）、Dear ImGui（DX11 backend，已內附於 `RemoveBG/Includes/ImGUI`）。
