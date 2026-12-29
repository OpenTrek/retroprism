#include "visual/text-fit.hpp"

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
    check(text(ActiveCount,"3",English)=="3 active"&&text(ActiveCount,"3",Spanish)=="3 activos","number in a text");

    // Longest value each counter can show.
    failures+=misfits(entries,[](Id id){return id==ActiveCount?"17 / 17":id==LastFrames?"120":"10";});
    return failures!=0;
}
