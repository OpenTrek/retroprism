#include "visual/i18n.hpp"
#include <cairo.h>
#include <cstdio>

using namespace retro::i18n;
static int failures=0;
static void check(bool ok,const char *why){
    if(ok)return;
    fprintf(stderr,"%s\n",why);
    ++failures;
}
static Lang with(const char *own,const char *all,const char *messages,const char *lang){
    auto set=[](const char *name,const char *value){value?setenv(name,value,1):unsetenv(name);};
    set("RETROPRISM_LANG",own);set("LC_ALL",all);set("LC_MESSAGES",messages);set("LANG",lang);
    return detect();
}
int main(){
    check(with("es",nullptr,nullptr,"en_US.UTF-8")==Spanish,"override beats the locale");
    check(with("en","es_AR.UTF-8",nullptr,nullptr)==English,"English override");
    check(with("fr",nullptr,nullptr,"es_AR.UTF-8")==Spanish,"unknown override falls back to the locale");
    check(with(nullptr,"es_AR.UTF-8","en_US","en_US")==Spanish,"LC_ALL first");
    check(with(nullptr,"","es_ES","en_US")==Spanish,"empty LC_ALL counts as unset");
    check(with(nullptr,"C","es_ES","es_ES")==English,"C locale is English");
    check(with(nullptr,nullptr,nullptr,"es")==Spanish,"bare code");
    check(with(nullptr,nullptr,nullptr,"est_EE")==English,"three letter code is not Spanish");
    check(with(nullptr,nullptr,nullptr,"pt_BR.UTF-8")==English,"other languages use English");
    check(with(nullptr,nullptr,nullptr,nullptr)==English,"default");
    check(text(Mission,"10",English)=="Mission 10"&&text(Mission,"10",Spanish)=="Misión 10","number in a text");

    auto surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,8,8);
    auto cr=cairo_create(surface);
    cairo_select_font_face(cr,"DejaVu Sans",CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_BOLD);
    for(auto &e:entries)for(int lang=0;lang<Languages;++lang){
        // Longest value each counter can show.
        auto line=text(e.id,e.id==ActiveCount?"17 / 17":e.id==LastFrames?"120":"10",Lang(lang));
        check((std::string(e.text[0]).find("{}")==std::string::npos)==
              (std::string(e.text[lang]).find("{}")==std::string::npos),"number missing in one language");
        cairo_set_font_size(cr,e.size);
        cairo_text_extents_t bounds;
        cairo_text_extents(cr,line.c_str(),&bounds);
        if(bounds.x_advance>e.room){
            fprintf(stderr,"%.0f px in %d: %s\n",bounds.x_advance,e.room,line.c_str());
            ++failures;
        }
    }
    cairo_destroy(cr);
    cairo_surface_destroy(surface);
    return failures!=0;
}
