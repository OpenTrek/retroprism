#pragma once
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <string>

// Panel texts in every language. Settings files and logs use stable keys instead.
namespace retro::i18n {
enum Lang {English,Spanish,Languages};
enum Id {
    Detail,DetailHint,Bilinear,BilinearHint,Fill,FillHint,Contrast,ContrastHint,
    Saturation,SaturationHint,Metal,MetalHint,Normal,NormalHint,Fxaa,FxaaHint,Cas,CasHint,
    Bloom,BloomHint,Hdr,HdrHint,Light,LightHint,Ssao,SsaoHint,Nebula,NebulaHint,
    Shields,ShieldsHint,Particles,ParticlesHint,Hud,HudHint,
    GraphicsHeader,InterfacePage,ModulesPage,Applied,Waiting,Off,HudLayout,HudToggle,
    MenuKeys,AllOff,AllOn,PreviewStop,PreviewHit,MenuClose,Saved,Unsaved,ActiveCount,
    StatsHeader,LastFrames,GpuUse,CpuUse,CpuSubmit,Present,Draws,
    DevHeader,DevTitle,Federation,Dominion,Mission,Current,DevKeys,DevNote,
    Count
};
// size is the font size and room the widest line, in pixels, that the layout
// allows. "{}" stands for a number.
struct Entry {Id id;int size,room;const char *text[Languages];};
constexpr int NameSize=19,NameRoom=262,HintSize=16,HintRoom=426;
#define RETRO_MODULE(id,enName,enHint,esName,esHint) \
    {id,NameSize,NameRoom,{enName,esName}},{id##Hint,HintSize,HintRoom,{enHint,esHint}}
inline constexpr Entry entries[]={
    RETRO_MODULE(Detail,"Texture detail","Sharpens the fine lines of the hull.",
        "Detalle de textura","Realza las líneas finas del casco."),
    RETRO_MODULE(Bilinear,"Bilinear filter","Smooths the pixels of enlarged textures.",
        "Filtro bilineal","Suaviza los píxeles al ampliar una textura."),
    RETRO_MODULE(Fill,"Fill light","Brightens faces that get little light.",
        "Luz de relleno","Aclara las caras con poca iluminación."),
    RETRO_MODULE(Contrast,"Contrast","Separates shadows from bright areas.",
        "Contraste","Separa las sombras de las zonas brillantes."),
    RETRO_MODULE(Saturation,"Saturation","Deepens the color of the materials.",
        "Saturación","Intensifica el color de los materiales."),
    RETRO_MODULE(Metal,"Metal · GGX","Light reflections that follow the hull angle.",
        "Metal · GGX","Reflejos de luz según el ángulo del casco."),
    RETRO_MODULE(Normal,"Normal mapping","Builds surface relief from the texture.",
        "Mapa de normales","Genera relieve a partir de la textura."),
    RETRO_MODULE(Fxaa,"Antialiasing · FXAA","Smooths high contrast edges.",
        "Antialiasing · FXAA","Suaviza los bordes de alto contraste."),
    RETRO_MODULE(Cas,"Sharpness · CAS","Adapts sharpening to local contrast.",
        "Nitidez · CAS","Ajusta el enfoque al contraste local."),
    RETRO_MODULE(Bloom,"Selective bloom","Spreads the light of engines and weapons.",
        "Bloom selectivo","Difunde la luz de motores y disparos."),
    RETRO_MODULE(Hdr,"HDR and tone mapping","Fits bright highlights to the display.",
        "HDR y mapeo tonal","Comprime las altas luces para la pantalla."),
    RETRO_MODULE(Light,"Dynamic light","Lights up surfaces close to flashes.",
        "Luz dinámica","Ilumina superficies cerca de destellos."),
    RETRO_MODULE(Ssao,"Occlusion · SSAO","Shades joints and cavities.",
        "Oclusión · SSAO","Sombrea las uniones y las cavidades."),
    RETRO_MODULE(Nebula,"Badlands HD","Turbulent clouds and plasma columns.",
        "Badlands HD","Nubes turbulentas y columnas de plasma."),
    RETRO_MODULE(Shields,"HD shield impacts","Ripples on the ship that was hit. P to test.",
        "Impactos de escudo HD","Ondas sobre la nave alcanzada. P para probar."),
    RETRO_MODULE(Particles,"HD combat effects","Explosions, plasma, weapon fire and sparks.",
        "Efectos de combate HD","Explosiones, plasma, disparos y chispas."),
    RETRO_MODULE(Hud,"HUD HD Classic","Lower console, radar and command wheel.",
        "HUD HD Classic","Panel inferior, radar y rueda de comandos."),
    {GraphicsHeader,15,380,{"RETROPRISM    /    GRAPHICS","RETROPRISM    /    GRÁFICOS"}},
    {InterfacePage,31,330,{"Interface","Interfaz"}},
    {ModulesPage,31,330,{"3D modules","Módulos 3D"}},
    {Applied,14,80,{"Applied","Aplicado"}},
    {Waiting,14,80,{"Waiting","En espera"}},
    {Off,14,80,{"Off","Apagado"}},
    {HudLayout,16,418,{"Keeps the original positions and colors.","Conserva las posiciones y colores originales."}},
    {HudToggle,16,418,{"You can toggle the HUD during a mission.","Podés alternar el HUD durante la misión."}},
    {MenuKeys,15,426,{"↑ ↓   Select       ← →   Page       Enter   Toggle","↑ ↓   Elegir       ← →   Página       Enter   Alternar"}},
    {AllOff,16,205,{"T   Turn all off","T   Apagar todos"}},
    {AllOn,16,205,{"T   Turn all on","T   Prender todos"}},
    {PreviewStop,16,205,{"P   Stop test","P   Fin de prueba"}},
    {PreviewHit,16,205,{"P   Test impact","P   Probar impacto"}},
    {MenuClose,15,150,{"F1 / Esc   Close","F1 / Esc   Cerrar"}},
    {Saved,15,120,{"Saved","Guardado"}},
    {Unsaved,15,120,{"Not saved","Sin guardar"}},
    {ActiveCount,15,135,{"{} active","{} activos"}},
    {StatsHeader,15,320,{"RETROPRISM    /    TELEMETRY","RETROPRISM    /    TELEMETRÍA"}},
    {LastFrames,14,220,{"Last {} frames","Últimos {} cuadros"}},
    {GpuUse,16,200,{"GPU usage","Uso de GPU"}},
    {CpuUse,16,200,{"System CPU","CPU del sistema"}},
    {CpuSubmit,16,200,{"GPU  /  CPU submit","GPU  /  envío CPU"}},
    {Present,16,200,{"Present","Presentación"}},
    {Draws,16,215,{"Draws  /  triangles","Dibujos  /  triángulos"}},
    {DevHeader,15,430,{"RETROPRISM    /    DEVELOPMENT","RETROPRISM    /    DESARROLLO"}},
    {DevTitle,27,472,{"Go to a mission","Ir a una misión"}},
    {Federation,17,230,{"Federation","Federación"}},
    {Dominion,17,230,{"Dominion","Dominion"}},
    {Mission,16,150,{"Mission {}","Misión {}"}},
    {Current,13,66,{"current","actual"}},
    {DevKeys,14,472,{"↑ ↓ ← →  Select     Enter or click  Go     F4 / Esc  Close","↑ ↓ ← →  Elegir     Enter o clic  Ir     F4 / Esc  Cerrar"}},
    {DevNote,14,472,{"Empty fleet, 250000 credits and rank 5 captains.","Flota vacía, 250000 créditos y capitanes de rango 5."}}
};
#undef RETRO_MODULE
static_assert(std::size(entries)==Count);
static_assert([]{
    for(int i=0;i<Count;++i){
        if(entries[i].id!=i)return false;
        for(auto text:entries[i].text)if(!text||!*text)return false;
    }
    return true;
}(),"Every text needs its own row, in enum order, in both languages");

// Accepts a bare code or a locale name: es, es_AR.UTF-8, en-US.
inline bool parse(const char *name,Lang &lang){
    if(!name||!name[0]||!name[1]||(name[2]&&!strchr("_-.@",name[2])))return false;
    if(!strncmp(name,"es",2))lang=Spanish;
    else if(!strncmp(name,"en",2))lang=English;
    else return false;
    return true;
}
// RETROPRISM_LANG wins. Otherwise use the first locale variable that is set,
// in POSIX order, and English for any other language.
inline Lang detect(){
    Lang lang=English;
    if(parse(getenv("RETROPRISM_LANG"),lang))return lang;
    for(auto name:{"LC_ALL","LC_MESSAGES","LANG"}){
        auto value=getenv(name);
        if(!value||!*value)continue;
        parse(value,lang);
        break;
    }
    return lang;
}
inline Lang language(){
    static const Lang lang=detect();
    return lang;
}
inline const char *text(Id id,Lang lang=language()){return entries[id].text[lang];}
inline std::string text(Id id,const std::string &value,Lang lang=language()){
    std::string out=entries[id].text[lang];
    auto at=out.find("{}");
    return at==std::string::npos?out:out.replace(at,2,value);
}
}
