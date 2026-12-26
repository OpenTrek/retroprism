#pragma once
namespace retro::gl {
constexpr char damageFragment[]=R"(
uniform sampler2D damageField;
uniform int damageMask;
uniform float damageTime;
void shadeDamage(){
    vec3 field=texture(damageField,coord).rgb;
    vec2 px=vec2(textureSize(damageField,0));
    vec2 p=coord*px;
    float footprint=max(length(dFdx(p)),length(dFdy(p)));
    float detail=1.-smoothstep(.45,1.65,footprint);
    vec3 broad=textureLod(damageField,coord,2.).rgb;
    float grain=noise3(vec3(p*1.7,3.));
    float ash=smoothstep(.09,.72,.68*field.r+.42*broad.r+.14*(grain-.5)*detail);
    if((damageMask&1)!=0){
        // Cool, porous char with a warm oxide edge around the breach.
        vec3 oxidized=vec3(.20,.076,.032)*4.*ash*(1.-ash);
        vec3 carbon=vec3(.045,.051,.064)*(.65+grain*.55);
        result.rgb=mix(result.rgb,carbon+result.rgb*.44,ash*.84)+oxidized*.47;
    }
    if((damageMask&2)!=0){
        vec2 pitch=1./px;
        float slope=texture(damageField,coord+vec2(-pitch.x,pitch.y)).b
                   -texture(damageField,coord+vec2(pitch.x,-pitch.y)).b;
        float ribs=field.b*(.7+.3*grain);
        vec3 edge=vec3(.71,.78,.87)*max(0.,slope)*.52;
        result.rgb+=ash*(edge+vec3(.31,.33,.36)*ribs);
        result.rgb*=1.-.4*max(0.,-slope)*ash;
    }
    if((damageMask&4)!=0){
        float zone=noise3(vec3(p*.22,damageTime*.85));
        float pulse=.79+.32*zone+.09*sin(damageTime*6.+zone*19.);
        // Keep open black gaps cold. Embers gather around the remaining metal.
        float rim=smoothstep(.015,.23,broad.g+.55*broad.b);
        float coal=ash*rim*smoothstep(.47,.82,zone)*(.32+.68*grain);
        float heat=(field.g*1.28+field.b*.14+coal*.36)*pulse;
        vec3 fire=vec3(1.,.14,.016)*heat+vec3(.36,.55,.29)*heat*heat;
        result.rgb+=fire+vec3(.24,.045,.009)*broad.g;
        selectedLight=vec4(fire*1.18,1.);
    }
}
in vec3 localImpact;
uniform int impactCount,impactFx;
uniform vec4 impacts[48]; // center, radius and surface normal, residual heat
void shadeImpacts(){
    float pixel=max(length(dFdx(localImpact)),length(dFdy(localImpact)));
    for(int i=0;i<impactCount;++i){
        vec4 hit=impacts[2*i],axis=impacts[2*i+1];
        vec3 delta=(localImpact-hit.xyz)/hit.w;
        if(dot(delta,delta)>4.)continue;
        float depth=dot(delta,axis.xyz);
        vec3 planar=delta-depth*axis.xyz;
        float d=length(planar);
        float aa=clamp(pixel/hit.w,.012,.25);
        // Ragged cut fixed in object space, including across UV seams.
        float grain=noise3(localImpact*390.);
        float fracture=noise3(planar*4.+hit.xyz*17.);
        float tear=.44*(fracture-.5)+.19*(grain-.5);
        float r=d+tear;
        bool breach=hit.w>.07;
        float inner=breach?.44+.055*clamp((hit.w-.078)/.026,0.,3.):.26;
        if(abs(depth)>.46){
            // Dim the back wall behind the perforated plate.
            if(breach&&depth<0.)result.rgb*=mix(.16,1.,smoothstep(inner,1.,r));
            continue;
        }
        if(breach&&r<inner)discard;
        float charred=(1.-smoothstep(.55,1.48,r))*(1.-smoothstep(.25,.46,abs(depth)));
        if((impactFx&1)!=0){
            result.rgb=mix(result.rgb,vec3(.034,.024,.022)+grain*.047,charred*.99);
            result.rgb+=vec3(.20,.073,.012)*charred*(1.-charred);
        }
        float lip=1.-smoothstep(.035,.135+aa,abs(r-inner-.065));
        if((impactFx&2)!=0){
            float metal=lip*(.2+.65*grain);
            result.rgb+=vec3(.64,.69,.77)*metal;
        }
        if(!breach)result.rgb*=.12+.88*smoothstep(.05,inner+.06,r);
        if((impactFx&4)!=0){
            float pulse=.84+.16*sin(11.*damageTime+12.*grain);
            float cracks=smoothstep(.70,.88,noise3(planar*9.))*charred;
            float energy=(lip*(.18+.8*grain+.28*fracture)+cracks*.86)*pulse*(.58+.82*axis.w);
            vec3 glow=vec3(1.,.18,.014)*energy+vec3(.35,.48,.12)*energy*energy;
            glow+=vec3(.19,.043,.005)*axis.w*charred;
            result.rgb+=glow;
            selectedLight.rgb+=1.16*glow;
        }
    }
}
)";
}
