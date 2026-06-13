#version 330 core
out vec4 FragColor;
uniform float uIntensity;

void main() {
    float e = clamp(uIntensity / 10.0, 0.05, 1.0);
    FragColor = vec4(vec3(e), 1.0);
}
