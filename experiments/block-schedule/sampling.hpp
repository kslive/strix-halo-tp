// SPDX-License-Identifier: MIT
#pragma once
#include "../verified-drafts/requests.hpp"

// Select one comparison profile without modifying the server or sampler.
inline void sample_mode(Json& spec, char mode, unsigned seed, bool warm){
    // Insert at the top level before binding members of ordered_json.
    spec["server_temperature"]=mode!='G';
    auto& body=spec.at("body");
    require(one_of(Text(1,mode),{"T","O","R","G","D","L","M","H"}),"bad test mode");
    for(auto key:{"temperature","seed","min_p","top_p","top_k","min_keep","repetition_penalty",
                  "repeat_penalty","presence_penalty","frequency_penalty"})body.erase(key);
    const bool sdk=mode=='D'||mode=='L'||mode=='M'||mode=='H';
    if(mode=='O'||sdk){
        // Clear defaults before applying explicit client template choices.
        for(auto key:{"chat_template_kwargs","reasoning_effort","reasoning_budget_tokens","tool_choice"})
            body.erase(key);
        if(!warm)body["max_tokens"]=2048;
    }
    if(sdk){
        auto& kw=body["chat_template_kwargs"];
        kw=Json{{"enable_thinking",mode!='D'}};
        if(mode!='D')kw["reasoning_effort"]=mode=='L'?"low":mode=='M'?"medium":"high";
    }
    if(mode=='G')body["temperature"]=0.0;
    if(mode=='R')body["seed"]=int(7919+seed);
    if(mode!='G')require(!body.contains("temperature"),"client changed the temperature");
    if(mode!='R')require(!body.contains("seed"),"client supplied an unexpected seed");
}
