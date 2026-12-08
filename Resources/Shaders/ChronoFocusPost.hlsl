// スライム本編専用の処理。狙う範囲はくっきりさせ、時間方向のぼかしと寒色の
// 色調は周辺にだけかける。UI はその後で別に合成する。
Texture2D scene : register(t0);
Texture2D<float> sceneDepth : register(t3);
Texture2D colorLut : register(t1);
Texture2D<float4> gtao : register(t2);
Texture2D<float4> hdrBloom : register(t4);
Texture2D<float> fluidSurfaceDepth : register(t5);
Texture2D<float2> rtVisibility : register(t6);
Texture2D<float4> rtReflections : register(t7);
Texture2D<float4> rtIndirectLight : register(t8);
SamplerState linearClamp : register(s0);
cbuffer Post : register(b0) {
    // grow: 大きい物を飲んだ直後の縁の光の強さ (0〜1)。scanline: 走査線ではなく、積み木の山が月へ伸びる速さの演出の強さ (0〜1)
    float time,noise,strength,chroma,damage,scanline,slow,grow;
    float dofFocus,dofRange,dofStrength,dofNear;
    float dofFar,texelX,texelY,dofBossDepth;
    float bloom,lensFlare,grading,ambientOcclusion;
    float motionBlur,exposure,projectionX,projectionY;
    float useFluidDepth,rtStrength,rtReflection,rtIndirect;
    row_major float4x4 inverseViewProjection,previousViewProjection;
};
float viewDepth(float2 uv){
    uint w,h;sceneDepth.GetDimensions(w,h);int2 at=clamp(int2(uv*float2(w,h)),int2(0,0),int2(w-1,h-1));
    float depth=sceneDepth.Load(int3(at,0));
    float z=dofNear*dofFar/max(.0001,dofFar-depth*(dofFar-dofNear));
    if(useFluidDepth>.5){float fluid=fluidSurfaceDepth.Load(int3(at,0));if(fluid>0)z=min(z,fluid);}return z;}
float3 viewPosition(float2 uv,float z){return float3((uv*float2(2,-2)+float2(-1,1))/float2(projectionX,projectionY)*z,z);}
float ambientShadow(float2 uv,float z){
    if(z>dofFar*.95)return 1;float sum=0,weights=0;
    uint w,h;gtao.GetDimensions(w,h);int2 center=int2(uv*float2(w,h));
    // 双方向フィルターによる空間的な再構成で、手前の AO が遠くの面ににじまないようにする。
    [unroll]for(int y=-1;y<=1;++y)[unroll]for(int x=-1;x<=1;++x){
        int2 at=clamp(center+int2(x,y),int2(0,0),int2(w-1,h-1));float2 sample=gtao.Load(int3(at,0)).rg;
        float weight=exp(-abs(sample.y-z)/max(.08,z*.005))*(x==0?2:1)*(y==0?2:1);
        sum+=sample.x*weight;weights+=weight;
    }
    return lerp(1,weights>.0001?saturate(sum/weights):1,ambientOcclusion);
}
float3 highLight(float2 at){float3 c=scene.SampleLevel(linearClamp,saturate(at),0).rgb;
    float l=dot(c,float3(.2126,.7152,.0722));return c*saturate((l-1)/max(l,.0001));}
float3 lutGrade(float3 c){float3 p=saturate(c)*15;float low=floor(p.b),high=min(15,low+1);
    float2 a=float2(low*16+p.r+.5,p.g+.5)/float2(256,16),b=float2(high*16+p.r+.5,p.g+.5)/float2(256,16);
    return lerp(colorLut.SampleLevel(linearClamp,a,0).rgb,colorLut.SampleLevel(linearClamp,b,0).rgb,frac(p.b));}
float2 inverseDepthGradient(float2 uv,float z,float2 depthSize){
    float inv=1/max(z,.001);
    float left=1/viewDepth(uv-float2(1/depthSize.x,0)),right=1/viewDepth(uv+float2(1/depthSize.x,0));
    float up=1/viewDepth(uv-float2(0,1/depthSize.y)),down=1/viewDepth(uv+float2(0,1/depthSize.y));
    return float2(abs(left-inv)<abs(right-inv)?inv-left:right-inv,abs(up-inv)<abs(down-inv)?inv-up:down-inv);
}
float3 rayLighting(Texture2D<float4> light,float2 uv,float z){
    uint w,h;light.GetDimensions(w,h);int2 center=int2(uv*float2(w,h));float3 sum=0;float weights=0;
    float raw=dofFar/(dofFar-dofNear)-dofNear*dofFar/(dofFar-dofNear)/max(z,.001);
    uint dw,dh;sceneDepth.GetDimensions(dw,dh);int2 pixel=clamp(int2(uv*float2(dw,dh)),0,int2(dw,dh)-1);
    bool fluid=useFluidDepth>.5&&fluidSurfaceDepth.Load(int3(pixel,0))>0&&raw<sceneDepth.Load(int3(pixel,0))-.0000001;
    // 視点からの深度の逆数は、投影した平面上では線形になる。各サンプルの深度を
    // その平面上で予測し、遠くの急な地面で明るい行が交互に出ないようにする。
    float centerInverse=1/max(z,.001);
    float2 gradient=inverseDepthGradient(uv,z,float2(dw,dh));
    [unroll]for(int y=-2;y<=2;++y)[unroll]for(int x=-2;x<=2;++x){
        int2 at=clamp(center+int2(x,y),0,int2(w,h)-1);float4 tap=light.Load(int3(at,0));
        if(!all(isfinite(tap))||tap.a==0||((tap.a<0)!=fluid))continue;
        float2 tapUV=(floor((float2(at)+.5)/float2(w,h)*float2(dw,dh))+.5)/float2(dw,dh);
        float expected=1/max(.000001,centerInverse+dot(gradient,(tapUV-uv)*float2(dw,dh)));
        float weight=exp(-abs(abs(tap.a)-expected)/max(.06,z*.003))*exp(-float(x*x+y*y)*.3);
        weight*=tap.a!=0&&((tap.a<0)==fluid)?1:0;sum+=tap.rgb*weight;weights+=weight;
    }
    return weights>.0001?sum/weights:0;
}
float rtShadowFactor(float2 uv,float centerZ){
    if(rtStrength<=.001||centerZ>=dofFar*.95)return 1;float visibility=0,weights=0;
    uint w,h;rtVisibility.GetDimensions(w,h);int2 center=int2(uv*float2(w,h));
    uint dw,dh;sceneDepth.GetDimensions(dw,dh);float2 depthSize=float2(dw,dh);
    float2 gradient=inverseDepthGradient(uv,centerZ,depthSize);
    [unroll]for(int y=-1;y<=1;++y)[unroll]for(int x=-1;x<=1;++x){int2 at=clamp(center+int2(x,y),int2(0,0),int2(w-1,h-1));float2 tap=rtVisibility.Load(int3(at,0));
        if(!all(isfinite(tap))||tap.y<=0)continue;
        float2 tapUV=(floor((float2(at)+.5)/float2(w,h)*depthSize)+.5)/depthSize;
        float expected=1/max(.000001,1/centerZ+dot(gradient,(tapUV-uv)*depthSize));
        float weight=exp(-abs(tap.y-expected)/max(.15,centerZ*.008))*(x==0?2:1)*(y==0?2:1);
        visibility+=saturate(tap.x)*weight;weights+=weight;}
    return lerp(1,weights>.0001?saturate(visibility/weights):1,rtStrength);
}
// 環境遮蔽と RT 影による暗さ。DLSS 時はアップスケール前のジッター付き HDR シーンに
// 掛け合わせ (OcclusionComposite.hlsl)、DLSS に縁を解決させる。後からかけると
// 接地の影がジッターでちらつき、描画解像度の階段状のギザギザが
// 出ていた。
float occlusionFactor(float2 uv,float centerZ){
    float factor=rtShadowFactor(uv,centerZ);
    if(ambientOcclusion>.001)factor*=ambientShadow(uv,centerZ);
    return factor;
}
#ifndef RT_LIGHTING_COMPOSITE
float4 main(float4 position:SV_POSITION,float2 uv:TEXCOORD0):SV_TARGET {
    float3 original=scene.Sample(linearClamp,uv).rgb;
    float2 delta=uv-.5;
    float edge=smoothstep(.20,.62,length(delta));
    float amount=saturate(slow)*edge;
    float3 color=original;
    float centerZ=viewDepth(uv);
    [branch]if(motionBlur>.001&&centerZ<dofFar*.95){
        float raw=dofFar/(dofFar-dofNear)-dofNear*dofFar/(dofFar-dofNear)/max(centerZ,.001);
        float4 world=mul(float4(uv*float2(2,-2)+float2(-1,1),raw,1),inverseViewProjection);world/=world.w;
        float4 previous=mul(world,previousViewProjection);
        if(previous.w>.001){float2 old=previous.xy/previous.w*float2(.5,-.5)+.5;
            float2 velocity=(uv-old)*motionBlur*.5;
            float pixels=length(velocity/float2(texelX,texelY));velocity*=min(1,12/max(pixels,.001));
            if(pixels>.5){float3 sum=color;float weight=1;
                [unroll]for(int sample=1;sample<6;++sample){float2 at=saturate(uv-velocity*(sample/5.0));float depth=viewDepth(at);
                    float w=saturate(1-abs(depth-centerZ)/max(.5,centerZ*.03));sum+=scene.SampleLevel(linearClamp,at,0).rgb*w;weight+=w;}color=sum/weight;}}
    }
    // 通常のゲーム中は、時間方向のぼかしの 8 サンプルを丸ごと省く。
    [branch]if(amount>.001){float3 blurred=0;
        [unroll]for(int i=0;i<8;++i)blurred+=scene.Sample(linearClamp,saturate(uv-delta*(i/7.0)*.06*strength*amount)).rgb;
        color=lerp(original,blurred/8,amount*.8);
    }
    [branch]if(dofStrength>.001){
        float z=viewDepth(uv);
        float coc=saturate((z-dofFocus-dofRange)/100)*dofStrength;
        // ボスの深度の帯と、明るい攻撃 / 軌跡の色を残す。
        coc*=smoothstep(45,85,abs(z-dofBossDepth));
        float bright=max(original.r,max(original.g,original.b));
        float vivid=bright-min(original.r,min(original.g,original.b));
        coc*=1-smoothstep(.55,.85,bright)*smoothstep(.25,.55,vivid);
        [branch]if(coc>.03){
            const float2 taps[8]={float2(1,0),float2(-1,0),float2(0,1),float2(0,-1),float2(.707,.707),float2(-.707,.707),float2(.707,-.707),float2(-.707,-.707)};
            float2 radius=float2(texelX,texelY)*coc*4;
            float3 sum=color;float weight=1;
            [unroll]for(int sampleIndex=0;sampleIndex<8;++sampleIndex){float2 at=saturate(uv+taps[sampleIndex]*radius);
                float sampleZ=viewDepth(at);float w=smoothstep(dofFocus+dofRange-8,dofFocus+dofRange,sampleZ);
                // 別々の深度の面が輪郭の縁へにじまないようにする。
                w*=saturate(1-abs(sampleZ-z)/max(8,z*.03));
                sum+=scene.SampleLevel(linearClamp,at,0).rgb*w;weight+=w;}
            color=lerp(color,sum/weight,coc);
        }
    }
    [branch]if(rtStrength>.001||ambientOcclusion>.001)color*=occlusionFactor(uv,centerZ);
    [branch]if(rtReflection>.001&&centerZ<dofFar*.95)color+=rayLighting(rtReflections,uv,centerZ)*rtReflection;
    [branch]if(rtIndirect>.001&&centerZ<dofFar*.95)color+=rayLighting(rtIndirectLight,uv,centerZ)*rtIndirect;
    color=max(0,color);
    [branch]if(bloom>.001)color+=hdrBloom.SampleLevel(linearClamp,uv,0).rgb*bloom;
    [branch]if(lensFlare>.001){float3 flare=0;
        // 明るい光源のゴースト。暗い所はフレアに寄与しない。
        [unroll]for(int ghost=1;ghost<=3;++ghost)flare+=highLight(.5-(uv-.5)*(ghost*.65));
        color+=flare/3*lensFlare*pow(saturate(1-length(uv-.5)),2);
    }
    float luma=dot(color,float3(.2126,.7152,.0722));
    color=lerp(color,lerp(color,luma.xxx,.3)*float3(.80,1.05,1.18),amount*.6);
    color*=1-amount*.18;
    color=lerp(color,float3(.8,.08,.06),edge*damage*.22);
    // 大きくなった: 飲んだ直後だけ、画面の縁がうっすら金色に光ってすっと消える (主役は体としずくなので控えめに)
    [branch]if(grow>.001){float rim=smoothstep(.3,.8,length(delta*float2(1,1.2)))*grow;color+=float3(1,.72,.28)*rim*.08;}
    // 月へ伸びる速さ: 縁を暗くし (少し赤い)、縁から外へ流れる速さの筋を重ねる
    [branch]if(scanline>.001){
        float2 wide=delta*float2(1.78,1);float r=length(wide),angle=atan2(wide.y,wide.x);
        float dark=smoothstep(.3,1.05,r)*scanline;
        color=lerp(color,color*float3(.35,.18,.2),dark);
        float id=floor((angle+3.1416)*34);float h=frac(sin(id*12.9898)*43758.5453);
        float streak=step(.62,h)*pow(frac(r*1.4-time*(2.2+h*2.5)+h*7),10)*smoothstep(.32,.9,r);
        color+=float3(1,.85,.7)*streak*.55*scanline;
    }
    // シーンのライティングは線形 (sRGB のアルベドを読む)。UNORM の表示先には明示的な変換が要る。
    color=max(0,color*exposure);
    color=saturate((color*(2.51*color+.03))/(color*(2.43*color+.59)+.14));
    color=lerp(color*12.92,1.055*pow(color,1/2.4)-.055,step(.0031308,color));
    [branch]if(grading>.001)color=lerp(color,lutGrade(color),grading);
    return float4(color,1);
}
#endif
