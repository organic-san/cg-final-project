#pragma once

#include <GL/glew.h>
#include <glm/glm.hpp>
#include <vector>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>

using glm::mat3;
#include "ltc.h"

namespace ltc {

struct Textures {
    GLuint inv = 0;
    GLuint mag = 0;
    int    size = 0;
};

// 將 LUT 資料輸出成 PPM 圖片
inline void saveAsPPM(const std::string& filename, int n, const std::vector<float>& rgbaData, bool isMag) {
    std::ofstream f(filename, std::ios::binary);
    if (!f) {
        std::cerr << "[LTC] 無法建立圖片檔案: " << filename << "\n";
        return;
    }

    f << "P6\n" << n << " " << n << "\n255\n";

    std::vector<unsigned char> pixelData(n * n * 3);

    for (int i = 0; i < n * n; ++i) {
        if (isMag) {
            float r = rgbaData[i * 4 + 0] * 255.0f;
            pixelData[i * 3 + 0] = static_cast<unsigned char>(std::clamp(r, 0.0f, 255.0f));
            pixelData[i * 3 + 1] = 0;
            pixelData[i * 3 + 2] = 0;
        } else {
            float r = (rgbaData[i * 4 + 0] * 0.5f + 0.5f) * 255.0f;
            float g = (rgbaData[i * 4 + 1] * 0.5f + 0.5f) * 255.0f;
            float b = (rgbaData[i * 4 + 2] * 0.5f + 0.5f) * 255.0f;
            
            pixelData[i * 3 + 0] = static_cast<unsigned char>(std::clamp(r, 0.0f, 255.0f));
            pixelData[i * 3 + 1] = static_cast<unsigned char>(std::clamp(g, 0.0f, 255.0f));
            pixelData[i * 3 + 2] = static_cast<unsigned char>(std::clamp(b, 0.0f, 255.0f));
            // PPM 不支援 alpha 通道，M8 不輸出
        }
    }

    f.write(reinterpret_cast<const char*>(pixelData.data()), pixelData.size());
    std::cout << "[LTC] 成功導出視覺化圖片: " << filename << "\n";
}

inline GLuint makeTex(int n, const std::vector<float>& rgba) {
    GLuint t = 0;
    glGenTextures(1, &t);
    glBindTexture(GL_TEXTURE_2D, t);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA32F, n, n, 0, GL_RGBA, GL_FLOAT, rgba.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

// 將預先計算好的 LTC 表格上傳成 GL 貼圖
inline Textures upload() {
    const int n = ::size;
    std::vector<float> invData(n * n * 4);
    std::vector<float> magData(n * n * 4, 0.0f);
    //   [ m0   0   m6 ]      M[0][0]=m0  M[0][2]=m6
    //   [  0   m4   0 ]      M[1][1]=m4
    //   [ m2   0   m8 ]      M[2][0]=m2  M[2][2]=m8
    // 以 m4 = 1 做正規化
    for (int i = 0; i < n * n; ++i) {
        const double* m = tabMinv[i].m;
        double invCenter = 1.0 / m[4];
        invData[i * 4 + 0] = static_cast<float>(m[0] * invCenter); // M00
        invData[i * 4 + 1] = static_cast<float>(m[2] * invCenter); // M20（左下）
        invData[i * 4 + 2] = static_cast<float>(m[6] * invCenter); // M02（右上）
        invData[i * 4 + 3] = static_cast<float>(m[8] * invCenter); // M22
        magData[i * 4 + 0] = static_cast<float>(tabMagnitude[i]);
    }

    saveAsPPM("ltc_inv_visualization.ppm", n, invData, false);
    saveAsPPM("ltc_mag_visualization.ppm", n, magData, true);

    Textures tex;
    tex.size = n;
    tex.inv = makeTex(n, invData);
    tex.mag = makeTex(n, magData);
    return tex;
}

} // namespace ltc
