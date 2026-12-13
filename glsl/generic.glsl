/*[Vertex]*/
#version 330 core
layout(location=0) in vec3 aPos;
layout(location=1) in vec2 aUV;
layout(location=2) in vec4 aCol;
uniform mat4 uMVP;
out vec2 vUV;
out vec4 vCol;
out vec3 vWorld;
void main() {
    vUV = aUV;
    vCol = aCol;
    vWorld = aPos;
    gl_Position = uMVP * vec4(aPos, 1.0);
}

/*[Fragment]*/
#version 330 core
in vec2 vUV;
in vec4 vCol;
in vec3 vWorld;
uniform sampler2D uTexture;
uniform int uAlphaTest;
uniform int uLightCount;
uniform vec4 uLightPos[16];
uniform vec4 uLightColour[16];
out vec4 fragColor;
void main() {
    vec4 c = vCol * texture(uTexture, vUV);
    if (uAlphaTest == 1 && c.a <= 0.0) discard;
    if (uAlphaTest == 2 && c.a >= 0.5) discard;
    if (uAlphaTest == 3 && c.a < 0.5) discard;
    if (uAlphaTest == 4 && c.a < 0.75) discard;
    vec3 lit = vec3(0.0);
    if (uLightCount > 0) {
        vec3 n = abs(cross(dFdx(vWorld), dFdy(vWorld)));
        int best = (n.z >= n.x && n.z >= n.y) ? 2 : (n.y >= n.x ? 1 : 0);
        for (int i = 0; i < uLightCount; ++i) {
            float r = uLightPos[i].w;
            if (r <= 0.0) continue;
            vec3 dist = uLightPos[i].xyz - vWorld;
            float dAbs = abs(best == 2 ? dist.z : (best == 1 ? dist.y : dist.x));
            float dUse = clamp(r * 0.5 / max(dAbs, 0.0001), 0.1, best == 2 ? 1.4 : 1.5);
            float scale = 1.0 / (r * dUse);
            vec2 tc = 0.5 + (best == 2 ? dist.xy : (best == 1 ? dist.xz : dist.yz)) * scale;
            float modulate = dAbs > r ? 0.0 : (dAbs < r * 0.5 ? 1.0 : 2.0 * (r - dAbs) * scale);
            float t = length(clamp(tc, 0.0, 1.0) - 0.5);
            float profile = t <= 0.117 ? 1.0 : 0.5 + 0.5 * cos(3.14159265 * min(1.0, (t - 0.117) / 0.383));
            lit += min(uLightColour[i].rgb * modulate, vec3(1.0)) * profile;
        }
    }
    c.rgb += c.rgb * lit;
    fragColor = c;
}
