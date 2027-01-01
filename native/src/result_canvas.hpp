// SPDX-License-Identifier: MIT
#pragma once
#include "common.hpp"
#include <sstream>

namespace st::result_canvas {
inline constexpr View ink="#f6f7ff", dim="#c3cbe1", ember="#ff975f", cyan="#4aebdb", purple="#b4a5ff";
struct Canvas {
    std::ostringstream s;
    void text(int x,int y,int size,View value,View fill=ink,View anchor="start",
              int weight=600,bool mono=false) {
        s<<"<text x=\""<<x<<"\" y=\""<<y<<"\" fill=\""<<fill<<"\" text-anchor=\""<<anchor
         <<"\" font-size=\""<<size<<"\" font-weight=\""<<weight<<"\"";
        if(mono)s<<" font-family=\"ui-monospace,Menlo,Consolas,monospace\"";
        s<<">"<<escape_xml(value)<<"</text>\n";
    }
    void box(int x,int y,int w,int h,View fill,int r=0){
        s<<"<rect x=\""<<x<<"\" y=\""<<y<<"\" width=\""<<w<<"\" height=\""<<h<<"\" rx=\""
         <<r<<"\" fill=\""<<fill<<"\"/>\n";
    }
    void line(int x,int y,int end,int stop,View color){
        s<<"<path d=\"M"<<x<<" "<<y<<"L"<<end<<" "<<stop<<"\" stroke=\""<<color<<"\"/>\n";
    }
    Canvas(int w,int h,bool phone,View title,View desc) {
        s<<"<svg xmlns=\"http://www.w3.org/2000/svg\" width=\""<<w<<"\" height=\""<<h
         <<"\" viewBox=\"0 0 "<<w<<" "<<h<<"\" role=\"img\" aria-labelledby=\"t d\">\n"
         <<"<title id=\"t\">"<<escape_xml(title)<<"</title><desc id=\"d\">"<<escape_xml(desc)<<"</desc>\n";
        s<<R"svg(<defs>
<linearGradient id="base" x2="1" y2="1"><stop stop-color="#0e101d"/><stop offset="1" stop-color="#17192e"/></linearGradient>
<linearGradient id="warm"><stop stop-color="#ff9c5e"/><stop offset="1" stop-color="#f55048"/></linearGradient>
<linearGradient id="cool"><stop stop-color="#26bdbb"/><stop offset="1" stop-color="#4ef4dc"/></linearGradient>
<linearGradient id="shade"><stop stop-color="#3b285e" stop-opacity="0"/><stop offset="1" stop-color="#8374d9" stop-opacity=".17"/></linearGradient>
<pattern id="grid" width="72" height="36" patternUnits="userSpaceOnUse"><path d="M0 18 36 0 72 18 36 36Z" fill="none" stroke="#b5acff" stroke-width=".8" opacity=".17"/></pattern>
</defs>
)svg";
        box(0,0,w,h,"url(#base)",26);
        const int corner=phone?352:735;
        s<<"<path d=\"M"<<corner<<" 0H"<<w-26<<"Q"<<w<<" 0 "<<w<<" 26V154H"<<corner
         <<"Z\" fill=\"url(#shade)\"/>\n";
        s<<"<path d=\"M"<<corner<<" 0H"<<w-26<<"Q"<<w<<" 0 "<<w<<" 26V145H"<<corner+126
         <<"Z\" fill=\"url(#grid)\"/>\n";
        s<<"<g font-family=\"Inter,Arial,Helvetica,sans-serif\" style=\"font-variant-numeric:tabular-nums\">\n";
        // Paired traces echo the orange and turquoise USB4 links in the cover.
        s<<"<g transform=\"translate("<<w-188<<" 12)\" fill=\"none\" stroke-width=\"4\" stroke-linecap=\"round\">\n"
         <<R"svg(<path d="M4 20 57 47Q66 52 76 47L143 13" stroke="url(#warm)"/>
<path d="M4 33 57 60Q66 65 76 60L143 26" stroke="url(#cool)"/>
<path d="M4 46 57 73Q66 78 76 73L143 39" stroke="#a795fd"/>
</g>
)svg";
    }
    Text finish(){return s.str()+"</g>\n</svg>\n";}
};
} // namespace st::result_canvas
