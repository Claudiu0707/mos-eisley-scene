#version 410 core

in vec3 textureCoordinates;
out vec4 color;

uniform samplerCube skybox;
uniform float dayFactor;

void main() {
    color = texture(skybox, textureCoordinates);
    color.rgb *= mix(0.01f, 1.0f, dayFactor);
}