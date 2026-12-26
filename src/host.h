#pragma once
#include <cwctype>
#include <initializer_list>

static bool isVodkaHost(const wchar_t* name){
    for(const wchar_t* expected:{L"vodka.exe",L"vodka-continued.exe"}){
        const wchar_t* actual=name;
        const wchar_t* p=expected;
        while(*actual&&*p&&std::towlower(*actual)==std::towlower(*p)){++actual;++p;}
        if(!*actual&&!*p)return true;
    }
    return false;
}
