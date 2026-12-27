#include "hud.hpp"
#include "classic.hpp"
#include "type.hpp"
#include "chart.hpp"
#include "artwork.hpp"
#include <stdexcept>

static void check(bool test,const char *what){
    if(!test)throw std::runtime_error(what);
}

int main(){
    std::vector<uint16_t> words(65536);
    for(unsigned i=0;i<words.size();++i)words[i]=i;
    std::vector<uint32_t> expanded;
    hud::expandTextLayer(words,expanded);
    check(expanded.size()==words.size(),"text surface size");
    for(unsigned c:words){
        unsigned r=(c>>11)&31,g=(c>>5)&63,b=c&31;
        unsigned expected=(c?0xff000000u:0)|(r*255/31)|((g*255/63)<<8)|((b*255/31)<<16);
        check(expanded[c]==expected,"lossless keyed RGB565 text");
    }
    // Two nearly identical bitmap glyphs separated by a one-pixel gap.
    // A palette change in a single corner must survive without OCR or reflow.
    const std::vector<uint16_t> strip={
        0x4208,0xffff,0x4208,0,0x4208,0xffff,0x4208,
        0xffff,0,0xffff,0,0xffff,0,0xffff,
        0xffff,0,0xffff,0,0xffff,0,0xffff,
        0x4208,0xffff,0x4208,0,0x4208,0xffff,0x07e0
    };
    for(bool keyed:{true,false}){
        auto hd=hud::lettering(strip,7,4,keyed);
        check(hd.w==21&&hd.h==12,"unchanged lettering aspect ratio");
        for(int y=0;y<4;++y)for(int x=0;x<7;++x){
            unsigned c=strip[y*7+x];
            unsigned sample=hd.pixels[(3*y+1)*hd.w+3*x+1];
            check((sample>>24)==(!c&&keyed?0u:255u),"black ink or transparent gap");
            unsigned packed=((sample>>8)&0xf800)|((sample>>5)&0x7e0)|((sample>>3)&31);
            check(packed==c,"letter position, color or spacing");
        }
    }
    bool invalid=false;
    try{hud::lettering(strip,8,4,false);}catch(const std::runtime_error &){invalid=true;}
    check(invalid,"truncated lettering");
    // One synthetic type-22 glyph with two nonzero coverage levels.
    catalog::Bytes data(26,0);
    data[0]=2;data[18]=3;data[20]=5;data[22]=26;
    data.insert(data.end(),{2,2,2, 1,2,1, 0,2,0, 0,2,0, 2,2,2});
    hud::Fonts fonts;
    fonts.add(1,data);
    std::vector<uint16_t> frame(800*600);
    auto put=[&](int at,int ink){
        for(int i=0;i<15;++i)
            if(auto level=data[26+i])frame[at+800*(i/3)+i%3]=level==2?ink:123;
    };
    int p=800*500+100;
    put(p,0xf81f);
    frame[p+10]=0xabcd;
    auto &letters=fonts.extract(frame,false);
    check(letters.size()==1&&letters[0].x==100&&letters[0].y==500&&
          letters[0].color==0xf81f,"mission glyph or position");
    check(!frame[p]&&!frame[p+800]&&frame[p+10]==0xabcd,"mask removal");
    put(p,456);frame[p+800]=111;
    put(800*412+77,789);
    auto before=frame;
    check(fonts.extract(frame,false).empty()&&frame==before,"partial glyph or split viewport");
    std::fill(frame.begin(),frame.end(),321);
    put(p,0);
    before=frame;
    check(fonts.extract(frame,true).empty()&&frame==before,"isolated menu decoration");
    put(p+5,0);
    check(fonts.extract(frame,true).size()==2&&frame[p]==321&&frame[p+5]==321,"dark menu run");
    data.pop_back();
    invalid=false;
    try{fonts.add(1,data);}catch(const std::runtime_error &){invalid=true;}
    check(invalid,"truncated font");

    // Technical strikes are rasterized from paths. The 12px A must have
    // an arch with a counter, a solid crossbar and open space below it.
    auto surface=cairo_image_surface_create(CAIRO_FORMAT_A8,50,120);
    auto cr=cairo_create(surface);
    cairo_scale(cr,10,10);
    cairo_set_source_rgb(cr,1,1,1);
    check(hud::technical(cr,'A',5,5,12),"technical A");
    cairo_surface_flush(surface);
    auto mask=cairo_image_surface_get_data(surface);
    int stride=cairo_image_surface_get_stride(surface);
    check(mask[6*stride+21]>245&&mask[30*stride+21]==0&&mask[56*stride+21]>245&&
          mask[90*stride+21]==0&&mask[90*stride+5]>245,"12px A landmarks");
    check(!hud::technical(cr,'a',1,6,6),"no forced case conversion");
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    std::fill(frame.begin(),frame.end(),0);

    int w=64,h=32;
    std::vector<uint32_t> pixels(w*h,0);
    check(!hud::button("unrelated",pixels,w,h)&&w==64&&h==32,"unknown texture");
    check(!hud::button("64x32-58fb64c15d0d92ce3576ad54f4a14b3d08e1867abc5d1655c17e62cbddea3b4e",
                       pixels,w,h)&&w==64&&h==32,"keep original station lettering");
    check(hud::button("64x32-0ae00bd7fe9209411954fe6f741e169c71fa05de8622e27c6d76651659a9fbec",
                      pixels,w,h)&&w==192&&h==96,"unlettered cap dimensions");
    check(pixels[25*w+12]>>24==255&&pixels.back()==0,"coverage and padding");
    // Transparent RGB edges must stay premultiplied during enlargement.
    auto icon=hud::enlargeIcon({2,2,{0xffff0000,0,0xffff0000,0xffff0000}});
    check(icon.w==6&&icon.h==6&&icon.pixels.size()==36,"icon dimensions");
    check(icon.pixels[7]==0xffff0000&&icon.pixels[10]==0,"texel centers");
    check((icon.pixels[14]>>24)>220,"continuous diagonal");
    for(auto c:icon.pixels)
        check((c>>24)==((c>>16)&255)&&!(c&65535),"transparent red edge");
    auto single=hud::enlargeIcon({1,1,{0xff804020}});
    check(single.pixels==std::vector<uint32_t>(9,0xff804020),"edge clamp");
    invalid=false;
    try{hud::enlargeIcon({2,2,{0}});}catch(const std::runtime_error &){invalid=true;}
    check(invalid,"truncated icon");
    // Synthetic padded mission sprites exercise the same reconstruction
    // as the local archive without shipping any of the original artwork.
    auto build=[](int group,int index,int w,int h,unsigned ink=0xff93c4e0){
        return hud::classic::rebuild({w,h,std::vector<uint32_t>(w*h,ink)},group,index);
    };
    auto sample=[](const catalog::Image &im,int x,int y){return im.pixels.at((3*y+1)*im.w+3*x+1);};
    auto bezel=build(191,2,256,256);
    check(bezel.w==768&&bezel.h==768&&!sample(bezel,82,88)&&sample(bezel,4,88)&&
          !sample(bezel,190,90),"radar aperture, ring or padding");
    auto slot=build(183,10,128,64);
    check(sample(slot,6,5)&&!sample(slot,54,26)&&!sample(slot,79,40),"fleet cutout");
    auto summary=build(181,1,256,128);
    check(!sample(summary,80,55)&&sample(summary,80,99),"preview and status border");
    auto weapon=build(189,4,128,64);
    check(sample(weapon,45,12)&&!sample(weapon,19,25),"weapon bank and live readout");
    auto top=build(187,64,64,64),bottom=build(187,72,64,64);
    check(sample(top,3,33)&&!sample(top,3,3)&&sample(bottom,3,3)&&!sample(bottom,3,33),
          "independent mirrored shield LEDs");
    auto dim=build(188,5,128,32,0xff132548),bright=build(188,4,128,32);
    check(dim.pixels!=bright.pixels&&!sample(dim,89,8),"control state and padding");
    check(build(161,23,32,32).pixels.empty(),"captain portrait overwritten");
    hud::Artwork art;
    auto copy=pixels;
    check(!art.upgrade("unknown",pixels,w,h)&&pixels==copy,"unknown artwork");
    auto untouched=frame;
    art.menu(frame,640,480);
    check(!art.overlay()&&untouched==frame,"unexpected menu dimensions");
    art.menu(frame,800,600);
    check(!art.overlay()&&untouched==frame,"unrecognized menu");
    // Map captions use their own spacing. Match only the original strike
    // pixels, preserving the transparent gap under the software cursor.
    catalog::Bytes chartFont(420+18*5);
    int rec=2+12*('A'-32);
    chartFont[rec+4]=5;chartFont[rec+6]=18;
    chartFont[rec+8]=164;chartFont[rec+9]=1;
    chartFont[420+2]=8;chartFont[420+5+1]=4;
    std::vector<uint16_t> ink;
    auto button=hud::chart::button(chartFont,{0,0,15,"A A"},ink);
    check(button.w==45&&button.h==54&&ink[2]==0x7390&&ink[16]==0x39c8&&
          ink[12]==0x7390&&!ink[7],"map button mask and advance");
    chartFont.pop_back();
    invalid=false;
    try{hud::chart::button(chartFont,{0,0,5,"A"},ink);}
    catch(const std::runtime_error &){invalid=true;}
    check(invalid,"short map strike");
    std::vector<uint16_t> peer(82*21),active(peer);
    for(int y=2;y<19;++y)active[y*82+10]=0xf800;
    auto label=hud::chart::legend(active,82,21,"FEDERATION",16,peer);
    check(label.w==246&&label.h==63&&!label.pixels[0]&&
          label.pixels[20*246+29]==0xffff0000,"keyed faction color and position");
    for(size_t row=0;row<6;++row){
        int end=row==2?30:29;
        auto idle=hud::titlePose(row,0),hover=hud::titlePose(row,15);
        check(idle.width==1&&idle.height==1&&idle.face==1,"idle engraving");
        check(hover.width>1&&hover.height<1&&hover.face==0&&hover.rim==1,"luminous bevel");
        check(hud::titlePose(row,end).width>0&&!hud::titlePose(row,end+1).width,
              "collapse before flash");
    }
    // The sky plate must never hide unknown screens or live controls.
    std::vector<uint16_t> field(800*600,0);
    auto observed=field;
    hud::PointerMask chartPointer;
    observed[60*800+300]=0xffff;
    observed[532*800+208]=0xfeef;
    check(hud::chart::matches(field,observed,chartPointer),"map buttons and faction states");
    observed[400*800+459]=0x5a5a;
    check(!hud::chart::matches(field,observed,chartPointer),"changed map marker");
    chartPointer.x=459;chartPointer.y=400;chartPointer.ink[0]=0x5a5a;
    check(hud::chart::matches(field,observed,chartPointer),"pointer on map marker");
    check(!hud::chart::matches(field,{},chartPointer),"truncated star field");
    field[100*800+184]=0xffff;
    auto chart=hud::chart::background(field);
    auto at=[&](int x,int y){return chart.pixels[((y*9+4)/5)*chart.w+(x*9+4)/5];};
    check(chart.w==1440&&chart.h==1080&&!at(300,60)&&!at(208,532),"chart cutouts");
    check(at(184,100)>0xff555555&&at(180,100)==0xff000000,"isolated star position");
    check(at(693,448)==0xffff0008&&at(114,457)==0xff418152,"faction inks");
    check(at(374,491)==0xffa19c93&&at(459,400)==0xffc5c2c5,"system marker anchors");
    check(at(60,497)!=0xff000000&&at(60,502)==0xff000000,"chart guide width");
    // A live result changes across both tile seams. The cached partial
    // repaint must agree with a clean render, including after dismissal.
    hud::Results results;
    std::vector<uint16_t> report(800*600);
    check(!results.matches(report)&&!results.matches({}),"no results without a plate");
    auto &blank=results.render(report);
    check(blank.w==1440&&blank.h==1080,"native results viewport");
    for(int y=55;y<69;++y)for(int x=75;x<88;++x)
        report[y*800+x]=x<82?0x07e0:0xf800;
    auto changed=results.render(report);
    check(changed.pixels[108*1440+140]==0xff00ff00,"live result color");
    check(changed.pixels==hud::Results{}.render(report).pixels,"results tile boundaries");
    std::fill(report.begin(),report.end(),0);
    auto &clean=results.render(report);
    check(std::all_of(clean.pixels.begin(),clean.pixels.end(),[](auto c){return c==0xff000000;}),
          "results clear old score");

    // A synthetic two-state animation with a transparent margin and pointer.
    hud::TitleTrack track;
    track.top=50;
    std::vector<uint16_t> sky(800*600,0x0290),sprite(180*100);
    for(int y=38;y<60;++y)for(int x=12;x<168;++x)sprite[y*180+x]=0x42a1;
    track.add(sprite);
    sprite[50*180+100]=0xffff;
    track.add(sprite);
    track.add(std::vector<uint16_t>(180*100)); // blank transition
    frame=sky;
    for(int k=0;k<18000;++k)if(sprite[k])
        frame[(50+k/180)*800+320+k%180]=sprite[k];
    hud::PointerMask pointer;
    check(track.detect(frame,pointer)==1,"guest animation phase");
    check(track.detect(frame,pointer)==1,"stationary phase");
    int corner=800*98+376;
    pointer.ink[0]=0x51a4;pointer.ink[23]=0xe21a;
    frame[corner]=pointer.ink[0];frame[corner+801]=pointer.ink[23];
    check(track.detect(frame,pointer)==-1,"unrecognized overlay");
    check(pointer.locate(frame)&&pointer.covers(376,98)&&!pointer.covers(377,98),
          "cursor mask and transparent hole");
    check(track.detect(frame,pointer)==1,"occluded title");
    frame[corner+801]=0;
    check(!pointer.locate(frame)&&track.detect(frame,pointer)==-1,"partial pointer");
    track.restore(frame,sky,1);
    check(frame==sky&&track.detect(frame,pointer)==-1,"starfield restoration");
    check(!pointer.locate({0x51a4}),"truncated cursor surface");
    bool shortFrame=false;
    try{track.add({0});}catch(const std::runtime_error &){shortFrame=true;}
    check(shortFrame,"truncated animation");
}
