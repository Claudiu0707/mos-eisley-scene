#version 410 core

in vec3 fPosition;
in vec3 fNormal;
in vec2 fTexCoords;
in vec4 fragPosLightSpace;

out vec4 fColor;

//matrices
uniform mat4 model;
uniform mat4 view;
uniform mat3 normalMatrix;

//lighting
const int NR_POINT_LIGHTS = 16;
uniform vec3 pointLightPos[NR_POINT_LIGHTS];
uniform vec3 pointLightColor;
uniform vec3 lightDir;
uniform vec3 lightColor;
uniform float dayFactor;
// textures
uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform sampler2D shadowMap;
uniform int flatShading;

//components
vec3 ambient;
vec3 diffuse;
vec3 specular;
const float ambientStrength = 0.2f;
const float specularStrength = 0.5f;
const float shininess = 32.0f;

// point light coefficients
const float constant = 1.0f;
const float linear = 0.22f;
const float quadratic = 0.20f;

// fog
const float fogDensity = 0.0085f;
const vec4 fogColor = vec4(1.0f, 0.91f, 0.722f, 1.0f);

vec4 fragPosEye;
vec3 normalEye;
vec3 viewDir;

float computeFog() {
    float fragmentDistance = length(fragPosEye.xyz);
    float fogFactor = exp(-pow(fragmentDistance * fogDensity, 2));
    return clamp(fogFactor, 0.0f, 1.0f);
}

float computeShadow() {
    vec3 normalizedCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    normalizedCoords = normalizedCoords * 0.5 + 0.5;

    if (normalizedCoords.z > 1.0f) return 0.0f;

    float currentDepth = normalizedCoords.z;
    float bias = 0.0002f;

    float shadow = 0.0f;
    vec2 texelSize = 1.0f / vec2(textureSize(shadowMap, 0));
    for (int x = -1; x <= 1; x++) {
        for (int y = -1; y <= 1; y++) {
            // because the texture is set to clamp to border, a sample outside the texture returns a closestDepth of 1.0 => no shadow
            float closestDepth = texture(shadowMap, normalizedCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (currentDepth - bias > closestDepth) ? 1.0f : 0.0f;
        }
    }
    return shadow / 9.0f;
}

void computePointLight(vec3 lightPos) {
    vec3 lightPosEye = vec3(view * vec4(lightPos, 1.0f));
    vec3 lightDirN = normalize(lightPosEye - fragPosEye.xyz);

    //compute attenuation
    float dist = length(lightPosEye - fragPosEye.xyz);
    float att = 1.0f / (constant + linear * dist + quadratic * (dist * dist));

    //compute light
    ambient  += att * ambientStrength * pointLightColor;
    diffuse  += att * max(dot(normalEye, lightDirN), 0.0f) * pointLightColor;
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), shininess);
    specular += att * specularStrength * specCoeff * pointLightColor;
}

void computeDirLight() {
    //normalize light direction
    vec3 lightDirN = vec3(normalize(view * vec4(lightDir, 0.0f)));

    ambient  = ambientStrength * lightColor;
    diffuse  = max(dot(normalEye, lightDirN), 0.0f) * lightColor;
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), shininess);
    specular = specularStrength * specCoeff * lightColor;

    float shadow = computeShadow();
    diffuse  *= (1.0f - shadow);
    specular *= (1.0f - shadow);
}

void main()
{
    // eye space
    fragPosEye = view * model * vec4(fPosition, 1.0f);
    if (flatShading == 1) {
        normalEye = normalize(cross(dFdx(fragPosEye.xyz), dFdy(fragPosEye.xyz)));
    } else {
        normalEye = normalize(normalMatrix * fNormal);
    }
    viewDir = normalize(-fragPosEye.xyz);

    computeDirLight();
    for (int i = 0; i < NR_POINT_LIGHTS; i++) {
        computePointLight(pointLightPos[i]);
    }

    vec3 color = min((ambient + diffuse) * texture(diffuseTexture, fTexCoords).rgb + specular * texture(specularTexture, fTexCoords).rgb, 1.0f);

    float fogFactor = computeFog();
    vec4 fog = vec4(fogColor.rgb * dayFactor, 1.0f);
    fColor = mix(fog, vec4(color, 1.0f), fogFactor);
}