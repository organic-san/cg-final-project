# 電腦圖學期末專案：Real-Time Polygonal-Light Shading with Linearly Transformed Cosines

實作 LTC 面光源處理 render，讀取矩陣資料、重構矩陣、逆推到標準cosine空間，處理地平線切割，線段積分並加總，並乘上調整參數，得到該點的光照反射強度。

專案透過 C++ + OpenGL，在空間中建立一個發光板與一個平面的空間。可以透過 ImGUI 所提供的面板進行參數的調整，觀察不同地面與光源的狀態對反射造成的影響。

![pic](https://github.com/organic-san/cg-final-project/blob/main/pic/ltc-shading.png)

## build 方法

```bash
sudo apt install build-essential cmake libglfw3-dev libglew-dev libglm-dev
cmake -S . -B build
cmake --build build -j
./build/ltc_demo
```

## 操作方式

- `WASD`：移動鏡頭
- `空白鍵` / `左 Shift`：上升 / 下降
- 按住滑鼠左鍵拖曳：轉動視角
- 左上角控制面板：調整材質與光源參數

## 檔案說明

`./shaders` `./src`：實作程式碼

`ltc_inv_visualization.ppm` `ltc_mag_visualization.ppm`：產生的ppm光罩計算資料以圖片顯示的結果

`./pic`：照片示意圖 
- phong-shading.png 是將光照視為點光源計算的結果
- ltc-shading.png 是透過 LTC 計算光照的結果

`./data`：直接參照原始實作的檔案