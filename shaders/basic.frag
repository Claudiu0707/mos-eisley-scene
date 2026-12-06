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
const int NR_POINT_LIGHTS = 4;
uniform vec3 pointLightPos[NR_POINT_LIGHTS];
uniform vec3 pointLightColor;
uniform vec3 lightDir;
uniform vec3 lightColor;
// textures
uniform sampler2D diffuseTexture;
uniform sampler2D specularTexture;
uniform sampler2D shadowMap;
uniform int flatShading;

//components
vec3 ambient;
float ambientStrength = 0.2f;
vec3 diffuse;
vec3 specular;
float specularStrength = 0.5f;

// point light coefficients
float constant = 1.0f;
float linear = 0.22f;
float quadratic = 0.20f;

float computeFog() {
    vec4 fragmentPosEyeSpace = view * model * vec4(fPosition, 1.0f);
    float fogDensity = 0.0085f;
    float fragmentDistance = length(fragmentPosEyeSpace);
    float fogFactor = exp(-pow(fragmentDistance * fogDensity, 2));
    return clamp(fogFactor, 0.0f, 1.0f);
}

float computeShadow() {
    vec3 normalizedCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;

    normalizedCoords = normalizedCoords * 0.5 + 0.5;

    if (normalizedCoords.z > 1.0f) return 0.0f;

    float closestDepth = texture(shadowMap, normalizedCoords.xy).r;
    float currentDepth = normalizedCoords.z;

    float bias = 0.0002f;
    float shadow = currentDepth - bias > closestDepth ? 1.0f : 0.0f;

    return shadow;
}

void computePointLight(vec3 lightPos) {
    vec4 fragPosEye = view * model * vec4(fPosition, 1.0f);
    vec3 normalEye;
    if (flatShading == 1) {
        normalEye = normalize(cross(dFdx(fragPosEye.xyz), dFdy(fragPosEye.xyz)));
    } else {
        normalEye = normalize(normalMatrix * fNormal);
    }
    vec3 viewDir = normalize(- fragPosEye.xyz);

    vec3 lightPosEye = vec3(view * vec4(lightPos, 1.0f));
    vec3 lightDirN = normalize(lightPosEye - fragPosEye.xyz);

    //compute distance to light
    float dist = length(lightPosEye - fragPosEye.xyz);
    //compute attenuation
    float att = 1.0f / (constant + linear * dist + quadratic * (dist * dist));

    //compute light
    ambient += att * ambientStrength * pointLightColor;
    diffuse += att * max(dot(normalEye, lightDirN), 0.0f) * pointLightColor;
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), 32);
    specular += att * specularStrength * specCoeff * pointLightColor;
}

void computeDirLight()
{
    //compute eye space coordinates
    vec4 fragPosEye = view * model * vec4(fPosition, 1.0f);
    vec3 normalEye;
    if (flatShading == 1) {
        normalEye = normalize(cross(dFdx(fragPosEye.xyz), dFdy(fragPosEye.xyz)));
    } else {
        normalEye = normalize(normalMatrix * fNormal);
    }
    //normalize light direction
    vec3 lightDirN = vec3(normalize(view * vec4(lightDir, 0.0f)));

    //compute view direction (in eye coordinates, the viewer is situated at the origin
    vec3 viewDir = normalize(- fragPosEye.xyz);

    //compute ambient light
    ambient = ambientStrength * lightColor;

    //compute diffuse light
    diffuse = max(dot(normalEye, lightDirN), 0.0f) * lightColor;

    //compute specular light
    vec3 reflectDir = reflect(-lightDirN, normalEye);
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), 32);
    specular = specularStrength * specCoeff * lightColor;

    float shadow = computeShadow();
    diffuse *= (1.0f - shadow);
    specular *= (1.0f - shadow);
}

void main() 
{
    computeDirLight();
    for (int i = 0; i < NR_POINT_LIGHTS; i++) {
        computePointLight(pointLightPos[i]);
    }
    vec3 color = min((ambient + diffuse) * texture(diffuseTexture, fTexCoords).rgb + specular * texture(specularTexture, fTexCoords).rgb, 1.0f);

    float fogFactor = computeFog();
    vec4 fogColor = vec4(1.0f, 0.91f, 0.722f, 1.0f);
    fColor = fogColor * (1.0f - fogFactor) + vec4(color, 1.0f) * fogFactor;
}
