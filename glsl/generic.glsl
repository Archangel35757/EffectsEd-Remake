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
uniform int uCelestialMode;
uniform vec4 uCelestialDir[5];
uniform vec4 uCelestialColour[5];
uniform vec4 uCelestialParams[5];
uniform vec4 uCelestialExtra[5];
uniform vec4 uCelestialSky[3];
vec3 celestialSky(vec3 ray) {
    if(ray.z < 0.0) return vec3(0.0);
    float day=0.0;
    for(int i=0;i<2;++i) {
        if(uCelestialParams[i].w>0.5)
            day=max(day,smoothstep(-0.30901699,0.10452846,uCelestialDir[i].z)*min(1.0,uCelestialColour[i].w));
    }
    vec3 sky=mix(uCelestialSky[0].rgb,uCelestialSky[1].rgb,pow(clamp(ray.z,0.0,1.0),0.45));
    vec3 outColor=sky*(0.035+0.965*day);
    // Each layer adds its atmospheric halo, then its opaque physical disc.
    // Angular distance, not screen-space texture coordinates, defines the glow.
    for(int i=0;i<5;++i) {
        if(uCelestialExtra[i].x<0.5) continue;
        vec3 direction=uCelestialDir[i].xyz;
        float radius=uCelestialDir[i].w;
        float angle=acos(clamp(dot(ray,direction),-1.0,1.0));
        float strength=uCelestialColour[i].w;
        vec3 tint=uCelestialColour[i].rgb;
        float blur=max(0.00001,radius*uCelestialParams[i].y);
        float aa=max(0.00008,0.5*fwidth(angle));
        // A continuous Gaussian halo, wider than the edge blur.
        float width=max(0.012,radius*(2.0+3.0*uCelestialParams[i].y));
        float halo=exp(-0.5*(angle/width)*(angle/width));
        float twilight=(i<2)?0.22*smoothstep(-0.30901699,0.0,direction.z):0.0;
        float haloEnergy=max(uCelestialExtra[i].y,twilight)*uCelestialExtra[i].z;
        // At a total eclipse do not keep an artificial daylight-strength halo.
        if(direction.z>=0.0) haloEnergy=uCelestialExtra[i].y*uCelestialExtra[i].z;
        outColor+=tint*strength*uCelestialParams[i].x*halo*haloEnergy;
        float coverage=1.0-smoothstep(radius-aa,radius+aa,angle);
        float outside=max(0.0,angle-radius);
        float soft=exp(-0.5*(outside/blur)*(outside/blur));
        if(i<2) {
            // Keep the bright core, while letting the Gaussian shoulder blend smoothly.
            outColor+=tint*strength*soft*(1.0-coverage)*max(0.0,uCelestialParams[i].y)*2.5*uCelestialExtra[i].y;
            outColor=mix(outColor,tint*strength*3.0,coverage);
        } else {
            vec3 right=normalize(cross(abs(direction.z)>0.999?vec3(0.0,1.0,0.0):vec3(0.0,0.0,1.0),direction));
            vec3 up=cross(direction,right);
            float x=dot(ray,right)/sin(radius), y=dot(ray,up)/sin(radius);
            float z=sqrt(max(0.0,1.0-x*x-y*y));
            float phase=uCelestialParams[i].z;
            float incidence=x*sin(phase)-z*cos(phase);
            float lit=clamp(incidence*6.0,0.0,1.0);
            // Procedural low-frequency lunar albedo, not a square bitmap.
            float detail=0.78+0.12*sin(x*11.7+y*5.3)*sin(y*15.1-x*2.7)+0.10*sin(x*24.0-y*13.0)*sin(x*8.0+y*19.0);
            vec3 disc=tint*(0.012+lit*detail*strength*4.0);
            outColor+=tint*strength*soft*(1.0-coverage)*uCelestialParams[i].y*uCelestialExtra[i].z;
            outColor=mix(outColor,disc,coverage);
        }
    }
    return pow(max(outColor,vec3(0.0)),vec3(0.45454545));
}
vec3 celestialWater(vec3 world,vec3 base) {
    vec3 n=normalize(cross(dFdx(world),dFdy(world)));
    if(n.z<0.0) n=-n;
    vec3 reflected=reflect(-normalize(uCelestialSky[2].xyz-world),n);
    vec3 value=pow(max(base,vec3(0.0)),vec3(2.2));
    for(int i=0;i<5;++i) {
        if(uCelestialParams[i].w<0.5) continue;
        float d=max(0.0,dot(reflected,uCelestialDir[i].xyz));
        float spec=pow(d,48.0);
        value+=uCelestialColour[i].rgb*uCelestialColour[i].w*uCelestialExtra[i].y*uCelestialExtra[i].z*spec*0.8;
    }
    return pow(max(value,vec3(0.0)),vec3(0.45454545));
}

void main() {
    if(uCelestialMode==1) {fragColor=vec4(celestialSky(normalize(vWorld)),1.0);return;}
    vec4 c = vCol * texture(uTexture, vUV);
    if(uCelestialMode==2) c.rgb=celestialWater(vWorld,c.rgb);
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
