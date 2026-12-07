
#version 330 core

struct Light {
    vec3 ambient;
    vec3 diffuse;
    vec3 specular;
};

struct DirectionalLight {
    vec3 direction;
    Light light;
};

struct PointLight {
    vec3 position;
    Light light;

    float constant;
    float linear;
    float quadratic;
};

struct SpotLight {
    vec3 position;
    vec3 direction;
    Light light;

    float cutOff;
    float outerCutOff;

    float constant;
    float linear;
    float quadratic;
};

const int MAX_POINT_LIGHTS = 20;
const int MAX_SPOT_LIGHTS = 1;

out vec4 color;

in vec3 fragPos;
in vec3 our_normal;
in vec2 our_uv;

// Coordenadas originales del terreno
in vec2 uvBlendmap;

uniform int pointLightCount;
uniform int spotLightCount;

uniform DirectionalLight directionalLight;
uniform PointLight pointLights[MAX_POINT_LIGHTS];
uniform SpotLight spotLights[MAX_SPOT_LIGHTS];

uniform vec3 viewPos;
uniform sampler2D texture1;

// Texturas del terreno personalizado
uniform sampler2D blendMap;
uniform sampler2D textureSnow;
uniform sampler2D textureRoad;
uniform sampler2D textureFlowers;
uniform sampler2D textureEarth;

// Distingue el terreno de los demás modelos
uniform int usarBlendmap;

// Obtener la textura correspondiente
vec4 obtenerTextura() {

    // Mantener la textura original de los modelos
    if (usarBlendmap == 0) {
        return texture(texture1, our_uv);
    }

    // Leer los colores del blendmap
    vec3 blend = texture(blendMap, uvBlendmap).rgb;

    // Calcular la cantidad de nieve
    float nieve = max(
        1.0 - (blend.r + blend.g + blend.b),
        0.0
    );

    // Obtener nuestras cuatro texturas
    vec4 colorNieve = texture(textureSnow, our_uv);
    vec4 colorCamino = texture(textureRoad, our_uv);
    vec4 colorFlores = texture(textureFlowers, our_uv);
    vec4 colorTierra = texture(textureEarth, our_uv);

    // Mezclar las texturas según el blendmap
    vec4 resultado =
        colorNieve * nieve +
        colorCamino * blend.r +
        colorFlores * blend.g +
        colorTierra * blend.b;

    // Normalizar la mezcla
    float total = nieve + blend.r + blend.g + blend.b;

    return resultado / max(total, 0.0001);
}

// Iluminación direccional
vec3 calculateDirectionalLight(Light light, vec3 direction) {

    vec3 colorTextura = obtenerTextura().rgb;

    // Ambient
    vec3 ambient = light.ambient * colorTextura;

    // Diffuse
    vec3 normal = normalize(our_normal);
    vec3 lightDir = normalize(-direction);
    float diff = max(dot(normal, lightDir), 0.0);

    vec3 diffuse = light.diffuse * (diff * colorTextura);

    // Specular
    vec3 viewDir = normalize(viewPos - fragPos);
    vec3 reflectDir = reflect(-lightDir, normal);

    float spec = pow(
        max(dot(viewDir, reflectDir), 0.0),
        32.0
    );

    vec3 specular = light.specular * (spec * colorTextura);

    return ambient + diffuse + specular;
}

// Iluminación puntual
vec3 calculatePointLights() {

    vec3 result = vec3(0.0);

    for (int i = 0; i < pointLightCount; i++) {

        vec3 lightDir = normalize(
            fragPos - pointLights[i].position
        );

        float distance = length(
            pointLights[i].position - fragPos
        );

        float attenuation = 1.0 /
            (pointLights[i].constant +
             pointLights[i].linear * distance +
             pointLights[i].quadratic * distance * distance);

        result += attenuation * calculateDirectionalLight(
            pointLights[i].light,
            lightDir
        );
    }

    return result;
}

// Iluminación de focos
vec3 calculateSpotLights() {

    vec3 result = vec3(0.0);

    for (int i = 0; i < spotLightCount; i++) {

        vec3 lightDir = normalize(
            spotLights[i].position - fragPos
        );

        float theta = dot(
            lightDir,
            normalize(-spotLights[i].direction)
        );

        float epsilon =
            spotLights[i].cutOff -
            spotLights[i].outerCutOff;

        float intensity = clamp(
            (theta - spotLights[i].outerCutOff) / epsilon,
            0.0,
            1.0
        );

        float distance = length(
            spotLights[i].position - fragPos
        );

        float attenuation = 1.0 /
            (spotLights[i].constant +
             spotLights[i].linear * distance +
             spotLights[i].quadratic * distance * distance);

        result += intensity * attenuation *
            calculateDirectionalLight(
                spotLights[i].light,
                spotLights[i].direction
            );
    }

    return result;
}

void main() {

    // Obtener la textura normal o la mezcla del terreno
    vec4 colorText = obtenerTextura();

    // Descartar fragmentos transparentes
    if (colorText.a < 0.1)
        discard;

    // Aplicar iluminación
    color = vec4(
        calculateDirectionalLight(
            directionalLight.light,
            directionalLight.direction
        ) +
        calculatePointLights() +
        calculateSpotLights(),
        colorText.a
    );
}
