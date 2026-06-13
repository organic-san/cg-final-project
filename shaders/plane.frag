#version 330 core
out vec4 FragColor;

in vec3 vWorldPos;
in vec3 vNormal;

uniform vec3  uCamPos;
uniform float uRoughness;
uniform vec3  uDiffuse;
uniform vec3  uSpecular;
uniform float uIntensity;
uniform bool  uTwoSided;
uniform bool  uClipless;
uniform vec3  uLightPoints[4];

uniform sampler2D uLtcInv;
uniform sampler2D uLtcMag;

const float LUT_SIZE  = 64.0;
const float LUT_SCALE = (LUT_SIZE - 1.0) / LUT_SIZE;
const float LUT_BIAS  = 0.5 / LUT_SIZE;
const float PI        = 3.14159265359;

vec2 ltcUV(vec3 N, vec3 V) {
    float cosTheta = clamp(dot(N, V), 0.0, 1.0);
    vec2 uv = vec2(uRoughness, sqrt(1.0 - cosTheta));
    return uv * LUT_SCALE + LUT_BIAS;
}

// 在單位球面上沿著多邊形邊緣路徑積分
vec3 IntegrateEdgeVec(vec3 v1, vec3 v2) {
    float x = dot(v1, v2);
    float y = abs(x);
    // theta / sin(theta) 的有理函數近似，參考自原實作
    float a = 0.8543985 + (0.4965155 + 0.0145206 * y) * y;
    float b = 3.4175940 + (4.1616724 + y) * y;
    float v = a / b;
    float theta_sintheta = (x > 0.0) ? v
                                     : 0.5 * inversesqrt(max(1.0 - x * x, 1e-7)) - v;
    return cross(v1, v2) * theta_sintheta;
}

float IntegrateEdge(vec3 v1, vec3 v2) {
    return IntegrateEdgeVec(v1, v2).z;
}

// 矩形地平線裁切
void ClipQuad(inout vec3 L[5], out int n) {
    int config = 0;
    if (L[0].z > 0.0) config += 1;
    if (L[1].z > 0.0) config += 2;
    if (L[2].z > 0.0) config += 4;
    if (L[3].z > 0.0) config += 8;

    n = 0;
    if (config == 0) {
        // 沒有光
    } else if (config == 1) {
        n = 3;
        L[1] = -L[1].z * L[0] + L[0].z * L[1];
        L[2] = -L[3].z * L[0] + L[0].z * L[3];
    } else if (config == 2) {
        n = 3;
        L[0] = -L[0].z * L[1] + L[1].z * L[0];
        L[2] = -L[2].z * L[1] + L[1].z * L[2];
    } else if (config == 3) {
        n = 4;
        L[2] = -L[2].z * L[1] + L[1].z * L[2];
        L[3] = -L[3].z * L[0] + L[0].z * L[3];
    } else if (config == 4) {
        n = 3;
        L[0] = -L[3].z * L[2] + L[2].z * L[3];
        L[1] = -L[1].z * L[2] + L[2].z * L[1];
    } else if (config == 5) {
        n = 0; // 不可能發生
    } else if (config == 6) {
        n = 4;
        L[0] = -L[0].z * L[1] + L[1].z * L[0];
        L[3] = -L[3].z * L[2] + L[2].z * L[3];
    } else if (config == 7) {
        n = 5;
        L[4] = -L[3].z * L[0] + L[0].z * L[3];
        L[3] = -L[3].z * L[2] + L[2].z * L[3];
    } else if (config == 8) {
        n = 3;
        L[0] = -L[0].z * L[3] + L[3].z * L[0];
        L[1] = -L[2].z * L[3] + L[3].z * L[2];
        L[2] =  L[3];
    } else if (config == 9) {
        n = 4;
        L[1] = -L[1].z * L[0] + L[0].z * L[1];
        L[2] = -L[2].z * L[3] + L[3].z * L[2];
    } else if (config == 10) {
        n = 0; // 不可能發生
    } else if (config == 11) {
        n = 5;
        L[4] = L[3];
        L[3] = -L[2].z * L[3] + L[3].z * L[2];
        L[2] = -L[2].z * L[1] + L[1].z * L[2];
    } else if (config == 12) {
        n = 4;
        L[1] = -L[1].z * L[2] + L[2].z * L[1];
        L[0] = -L[0].z * L[3] + L[3].z * L[0];
    } else if (config == 13) {
        n = 5;
        L[4] = L[3];
        L[3] = L[2];
        L[2] = -L[1].z * L[2] + L[2].z * L[1];
        L[1] = -L[1].z * L[0] + L[0].z * L[1];
    } else if (config == 14) {
        n = 5;
        L[4] = -L[0].z * L[3] + L[3].z * L[0];
        L[0] = -L[0].z * L[1] + L[1].z * L[0];
    } else if (config == 15) {
        n = 4; // 整塊矩形都可見
    }

    if (n == 3) L[3] = L[0];
    if (n == 4) L[4] = L[0];
}

// 計算 LTC 積分
float LTC_Evaluate(vec3 N, vec3 V, vec3 P, mat3 Minv) {=
    vec3 T1 = normalize(V - N * dot(V, N));
    vec3 T2 = cross(N, T1);

    Minv = Minv * transpose(mat3(T1, T2, N));

    vec3 L[5];
    L[0] = Minv * (uLightPoints[0] - P);
    L[1] = Minv * (uLightPoints[3] - P);
    L[2] = Minv * (uLightPoints[2] - P);
    L[3] = Minv * (uLightPoints[1] - P);
    L[4] = L[3];

    // skip clipping 由 imgui 開啟
    if (uClipless) {
        L[0] = normalize(L[0]);
        L[1] = normalize(L[1]);
        L[2] = normalize(L[2]);
        L[3] = normalize(L[3]);

        float sum = IntegrateEdge(L[0], L[1])
                  + IntegrateEdge(L[1], L[2])
                  + IntegrateEdge(L[2], L[3])
                  + IntegrateEdge(L[3], L[0]);
        sum *= 0.5 / PI;
        return uTwoSided ? abs(sum) : max(0.0, sum);
    }

    int n;
    ClipQuad(L, n);
    if (n == 0) return 0.0;

    L[0] = normalize(L[0]);
    L[1] = normalize(L[1]);
    L[2] = normalize(L[2]);
    L[3] = normalize(L[3]);
    L[4] = normalize(L[4]);

    float sum = IntegrateEdge(L[0], L[1])
              + IntegrateEdge(L[1], L[2])
              + IntegrateEdge(L[2], L[3]);
    if (n >= 4) sum += IntegrateEdge(L[3], L[4]);
    if (n == 5) sum += IntegrateEdge(L[4], L[0]);

    sum *= 0.5 / PI;
    return uTwoSided ? abs(sum) : max(0.0, sum);
}

void main() {
    vec3 N = normalize(vNormal);
    vec3 V = normalize(uCamPos - vWorldPos);
    vec3 P = vWorldPos;

    vec2 uv = ltcUV(N, V);

    //   [ M00   0   M02 ]
    //   [  0    1    0  ]
    //   [ M20   0   M22 ]
    vec4 t = texture(uLtcInv, uv);
    mat3 Minv = mat3(
        vec3(t.x, 0.0, t.y),
        vec3(0.0, 1.0, 0.0),
        vec3(t.z, 0.0, t.w)
    );
    float mag = texture(uLtcMag, uv).r;

    // 鏡面反射帶入LTC
    // 漫反射帶入單位矩陣
    float spec = LTC_Evaluate(N, V, P, Minv);
    float diff = LTC_Evaluate(N, V, P, mat3(1.0));

    vec3 color = uIntensity * (uSpecular * (spec * mag) + uDiffuse * diff);

    color = color / (color + vec3(1.0));
    color = pow(color, vec3(1.0 / 2.2));

    // hash dither
    float dither = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453);
    color += (dither - 0.5) / 255.0;

    FragColor = vec4(color, 1.0);
}
