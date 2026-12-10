#version 330 core

in vec3 our_uv;
out vec4 color;

uniform samplerCube skybox;

void main()
{
    // El cubemap nuevo ya es nocturno: sin filtros rojizos ni tinte adicional.
    color = vec4(texture(skybox, normalize(our_uv)).rgb, 1.0);
}
