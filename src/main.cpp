#include <GL/glew.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"

#include <cstdio>
#include <array>
#include <string>

#include "shader.h"
#include "ltc_lut.h"

using namespace glm;

static int   gWidth  = 1280;
static int   gHeight = 720;
static const char* kRoot = PROJECT_ROOT;

struct Params {
    float roughness    = 0.25f;
    vec3  diffuseColor = vec3(1.0f);
    vec3  specularColor= vec3(0.23f);
    float intensity    = 4.0f;
    float width        = 8.0f;
    float height       = 8.0f;
    float rotY         = 0.0f;
    float rotZ         = 0.0f;
    bool  twoSided     = false;
    bool  clipless     = false;
};

// 計算面光源四個角落的 world pos
static std::array<vec3, 4> lightCorners(const Params& p) {
    float hw = p.width * 0.5f, hh = p.height * 0.5f;
    mat4 R = rotate(mat4(1.0f), radians(p.rotZ), vec3(0, 0, 1)) *
             rotate(mat4(1.0f), radians(p.rotY), vec3(0, 1, 0));
    vec3 center(0.0f, 6.0f, -4.0f);
    std::array<vec3, 4> local = {
        vec3(-hw, -hh, 0), vec3( hw, -hh, 0),
        vec3( hw,  hh, 0), vec3(-hw,  hh, 0)
    };
    std::array<vec3, 4> out;
    for (int i = 0; i < 4; ++i)
        out[i] = center + vec3(R * vec4(local[i], 0.0f));
    return out;
}

struct Mesh { GLuint vao = 0, vbo = 0; GLsizei count = 0; };

// 建立 Y = 0 地板平面
static Mesh makeGround() {
    float halfSize = 40.0f;
    float verts[] = {
        -halfSize, 0, -halfSize,   0, 1, 0,
         halfSize, 0, -halfSize,   0, 1, 0,
         halfSize, 0,  halfSize,   0, 1, 0,
        -halfSize, 0, -halfSize,   0, 1, 0,
         halfSize, 0,  halfSize,   0, 1, 0,
        -halfSize, 0,  halfSize,   0, 1, 0,
    };
    Mesh m; m.count = 6;
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(verts), verts, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glBindVertexArray(0);
    return m;
}

// 建立光源矩形 Mesh
static Mesh makeLightQuad() {
    Mesh m; m.count = 6;
    glGenVertexArrays(1, &m.vao);
    glGenBuffers(1, &m.vbo);
    glBindVertexArray(m.vao);
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, 6 * 3 * sizeof(float), nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float), (void*)0);
    glBindVertexArray(0);
    return m;
}

// 更新光源 vertex buffer
static void updateLightQuad(Mesh& m, const std::array<vec3, 4>& c) {
    vec3 tri[6] = { c[0], c[1], c[2], c[0], c[2], c[3] };
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(tri), tri);
}

struct Camera {
    vec3  pos   = vec3(0.0f, 9.0f, 22.0f);
    float yaw   = -90.0f;
    float pitch = -14.0f;
    float speed = 12.0f;
    float sens  = 0.12f;

    vec3 front() const {
        float cy = cos(radians(yaw)),   sy = sin(radians(yaw));
        float cp = cos(radians(pitch)), sp = sin(radians(pitch));
        return normalize(vec3(cy * cp, sp, sy * cp));
    }
};

// 字型
static const char* findChineseFont() {
    static const char* candidates[] = {
        "C:/Windows/Fonts/msjh.ttc",                                  
        "C:/Windows/Fonts/msjhl.ttc",
        "C:/Windows/Fonts/mingliu.ttc",                               
        "/mnt/c/Windows/Fonts/msjh.ttc",                              
        "/mnt/c/Windows/Fonts/mingliu.ttc",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",     
        "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
    };
    for (const char* path : candidates) {
        if (FILE* f = fopen(path, "rb")) { fclose(f); return path; }
    }
    return nullptr;
}

int main() {
    if (!glfwInit()) { fprintf(stderr, "glfwInit failed\n"); return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(gWidth, gHeight, "LTC Area Light", nullptr, nullptr);
    if (!window) { fprintf(stderr, "window creation failed\n"); glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    glewExperimental = GL_TRUE;
    if (glewInit() != GLEW_OK) { fprintf(stderr, "glewInit failed\n"); return 1; }

    // 初始化 ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    if (const char* fontPath = findChineseFont()) {
        ImGui::GetIO().Fonts->AddFontFromFileTTF(
            fontPath, 18.0f, nullptr,
            ImGui::GetIO().Fonts->GetGlyphRangesChineseFull());
    } else {
        fprintf(stderr, "[font] no CJK font found; UI will show tofu for Chinese\n");
    }

    ltc::Textures lut = ltc::upload();
    std::string sh = std::string(kRoot) + "/shaders/";
    GLuint planeProg = gl::loadProgram(sh + "plane.vert", sh + "plane.frag");
    GLuint lightProg = gl::loadProgram(sh + "light.vert", sh + "light.frag");
    Mesh ground = makeGround();
    Mesh lightQuad = makeLightQuad();

    Params params;
    Camera cam;

    double tPrev = glfwGetTime();
    bool   dragging = false;
    double lastX = 0.0, lastY = 0.0;

    glEnable(GL_DEPTH_TEST);

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();
        glfwGetFramebufferSize(window, &gWidth, &gHeight);

        // camera control
        double tNow = glfwGetTime();
        float  dt   = static_cast<float>(tNow - tPrev);
        tPrev = tNow;

        ImGuiIO& io = ImGui::GetIO();

        if (!io.WantCaptureKeyboard) {
            vec3 f = cam.front();
            vec3 r = normalize(cross(f, vec3(0, 1, 0)));
            float v = cam.speed * dt;
            if (glfwGetKey(window, GLFW_KEY_W)          == GLFW_PRESS) cam.pos += f * v;
            if (glfwGetKey(window, GLFW_KEY_S)          == GLFW_PRESS) cam.pos -= f * v;
            if (glfwGetKey(window, GLFW_KEY_A)          == GLFW_PRESS) cam.pos -= r * v;
            if (glfwGetKey(window, GLFW_KEY_D)          == GLFW_PRESS) cam.pos += r * v;
            if (glfwGetKey(window, GLFW_KEY_SPACE)      == GLFW_PRESS) cam.pos += vec3(0, 1, 0) * v;
            if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) cam.pos -= vec3(0, 1, 0) * v;
        }

        double mx, my;
        glfwGetCursorPos(window, &mx, &my);
        bool lmb = glfwGetMouseButton(window, GLFW_MOUSE_BUTTON_LEFT) == GLFW_PRESS;
        if (lmb && !io.WantCaptureMouse && !dragging) { dragging = true; lastX = mx; lastY = my; }
        if (!lmb) dragging = false;
        if (dragging) {
            cam.yaw   += static_cast<float>(mx - lastX) * cam.sens;
            cam.pitch -= static_cast<float>(my - lastY) * cam.sens;
            cam.pitch  = clamp(cam.pitch, -89.0f, 89.0f);
            lastX = mx; lastY = my;
        }

        // imgui input
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGui::Begin(u8"控制面板");
        ImGui::SliderFloat(u8"粗糙度", &params.roughness, 0.01f, 1.0f);
        ImGui::ColorEdit3(u8"漫反射顏色", &params.diffuseColor.x);
        ImGui::ColorEdit3(u8"鏡面反射顏色", &params.specularColor.x);
        ImGui::SliderFloat(u8"光源強度", &params.intensity, 0.0f, 10.0f);
        ImGui::SliderFloat(u8"寬度",  &params.width,  0.5f, 20.0f);
        ImGui::SliderFloat(u8"高度", &params.height, 0.5f, 20.0f);
        ImGui::SliderFloat(u8"Y 軸旋轉", &params.rotY, -180.0f, 180.0f);
        ImGui::SliderFloat(u8"Z 軸旋轉", &params.rotZ, -180.0f, 180.0f);
        ImGui::Checkbox(u8"雙面光源", &params.twoSided);
        ImGui::Checkbox(u8"Clipless 近似", &params.clipless);
        ImGui::Separator();
        ImGui::TextUnformatted(u8"操作：WASD 移動、空白鍵/左Shift 升降");
        ImGui::TextUnformatted(u8"按住滑鼠左鍵拖曳可轉動視角");
        ImGui::Text(u8"%.1f FPS", ImGui::GetIO().Framerate);
        ImGui::End();

        mat4 proj = perspective(radians(45.0f), (float)gWidth / (float)gHeight, 0.1f, 200.0f);
        vec3 camPos = cam.pos;
        mat4 view = lookAt(cam.pos, cam.pos + cam.front(), vec3(0, 1, 0));

        auto corners = lightCorners(params);
        updateLightQuad(lightQuad, corners);

        // render
        glViewport(0, 0, gWidth, gHeight);
        glClearColor(0.02f, 0.02f, 0.02f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // floor
        glUseProgram(planeProg);
        glUniformMatrix4fv(glGetUniformLocation(planeProg, "uProj"), 1, GL_FALSE, value_ptr(proj));
        glUniformMatrix4fv(glGetUniformLocation(planeProg, "uView"), 1, GL_FALSE, value_ptr(view));
        glUniform3fv(glGetUniformLocation(planeProg, "uCamPos"), 1, value_ptr(camPos));
        glUniform1f(glGetUniformLocation(planeProg, "uRoughness"), params.roughness);
        glUniform3fv(glGetUniformLocation(planeProg, "uDiffuse"), 1, value_ptr(params.diffuseColor));
        glUniform3fv(glGetUniformLocation(planeProg, "uSpecular"), 1, value_ptr(params.specularColor));
        glUniform1f(glGetUniformLocation(planeProg, "uIntensity"), params.intensity);
        glUniform1i(glGetUniformLocation(planeProg, "uTwoSided"), params.twoSided ? 1 : 0);
        glUniform1i(glGetUniformLocation(planeProg, "uClipless"), params.clipless ? 1 : 0);
        for (int i = 0; i < 4; ++i) {
            std::string name = "uLightPoints[" + std::to_string(i) + "]";
            glUniform3fv(glGetUniformLocation(planeProg, name.c_str()), 1, value_ptr(corners[i]));
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, lut.inv);
        glUniform1i(glGetUniformLocation(planeProg, "uLtcInv"), 0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, lut.mag);
        glUniform1i(glGetUniformLocation(planeProg, "uLtcMag"), 1);
        glBindVertexArray(ground.vao);
        glDrawArrays(GL_TRIANGLES, 0, ground.count);

        // light source
        glUseProgram(lightProg);
        glUniformMatrix4fv(glGetUniformLocation(lightProg, "uProj"), 1, GL_FALSE, value_ptr(proj));
        glUniformMatrix4fv(glGetUniformLocation(lightProg, "uView"), 1, GL_FALSE, value_ptr(view));
        glUniform1f(glGetUniformLocation(lightProg, "uIntensity"), params.intensity);
        glBindVertexArray(lightQuad.vao);
        glDrawArrays(GL_TRIANGLES, 0, lightQuad.count);

        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        glfwSwapBuffers(window);
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
