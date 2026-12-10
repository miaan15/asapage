#version 330

#define MAX_LIGHT_NUM 3

in vec3 fragPosition;
in vec2 fragTexCoord;
in vec3 fragNormal;

uniform sampler2D texture0;
uniform vec4 colDiffuse;

uniform vec3 viewPos;
uniform vec4 ambient;

struct Light {
    int  enabled;
    vec3 dir;
    vec4 color;
};

uniform Light lights[MAX_LIGHT_NUM];

out vec4 finalColor;

void main() {
    vec4 texelColor = texture(texture0, fragTexCoord)*colDiffuse;
    vec3 normal = normalize(fragNormal);
    vec3 viewDir = normalize(viewPos - fragPosition);

    vec3 lightAccum = ambient.rgb;

    for (int i = 0; i < MAX_LIGHT_NUM; i++) {
        if (lights[i].enabled == 1) {
            vec3 lightDir = normalize(-lights[i].dir);
            float ndotl = max(dot(normal, lightDir), 0.0);

            vec3 halfDir = normalize(lightDir + viewDir);
            float spec = pow(max(dot(normal, halfDir), 0.0), 32.0);

            lightAccum += lights[i].color.rgb*(ndotl + spec*0.25);
        }
    }

    finalColor = vec4(texelColor.rgb*lightAccum, texelColor.a);
}
