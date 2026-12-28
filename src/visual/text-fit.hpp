#pragma once
#include "i18n.hpp"
#include <cairo.h>
#include <cstdio>

namespace retro::i18n {
// For tests: how many rows of a table are wider than their room or lack their
// number in one language. longest(id) is the longest value "{}" can show.
template<class Key,size_t N,class Longest> int misfits(const Entry<Key> (&table)[N],Longest longest){
    int failures=0;
    auto surface=cairo_image_surface_create(CAIRO_FORMAT_ARGB32,8,8);
    auto cr=cairo_create(surface);
    cairo_select_font_face(cr,"DejaVu Sans",CAIRO_FONT_SLANT_NORMAL,CAIRO_FONT_WEIGHT_BOLD);
    for(auto &e:table)for(int lang=0;lang<Languages;++lang){
        auto line=text(e,longest(e.id),Lang(lang));
        if(!strstr(e.text[0],"{}")!=!strstr(e.text[lang],"{}")){
            fprintf(stderr,"Number missing in one language: %s\n",e.text[lang]);
            ++failures;
        }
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
    return failures;
}
}
