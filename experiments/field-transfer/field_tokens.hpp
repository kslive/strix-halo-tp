// SPDX-License-Identifier: MIT
#pragma once
#include "weave.hpp"
#include <span>

namespace strix_weave {
// Reject a free-form suffix before decoding any of the input. This
// screen reads only the confirmed history and the sampled anchor.
inline bool potential(view observed) {
    auto out=split(observed,4096);
    if(out.size()<15)return false;
    if(group(static_cast<unsigned char>(out.back()[0])))out.pop_back();
    static const words empty;
    for(size w=5;w<=std::min(max_period,out.size()/3);++w) {
        lattice shape{empty,out,3,w};
        if(shape.inspect())return true;
    }
    return false;
}

using token=std::int32_t;
using span=std::span<const token>;
using block=std::vector<token>;
template<class Model>
inline block forecast(const Model& model,span ids,token anchor,size boundary,size allowance) {
    if(ids.size()>1048576||boundary<8||boundary>ids.size()||ids.size()-boundary<22||
       allowance<6||allowance>64)return {};
    const auto vocab=static_cast<size>(model.VocabSize());
    const auto bad=[&](token v){return v<0||static_cast<size>(v)>=vocab;};
    const auto history=ids.last(std::min<size>(ids.size()-boundary,511));
    if(bad(anchor)||std::any_of(history.begin(),history.end(),bad))return {};
    block verified(history.begin(),history.end());
    verified.push_back(anchor);
    const auto observed=model.Decode(verified);
    if(observed.size()<24||observed.size()>max_out||!potential(observed))return {};
    const auto prompt=ids.first(boundary).last(std::min<size>(boundary,4096));
    if(std::any_of(prompt.begin(),prompt.end(),bad))return {};
    const auto prediction=propose(model.Decode(prompt),observed);
    if(prediction.empty()||prediction.find("<|")!=text::npos)return {};
    // Re-tokenize across the join. Keep both the token prefix and its
    // decoded bytes unchanged even at numeric and multi-byte boundaries.
    const auto tail=span(verified).last(std::min<size>(24,verified.size()));
    const auto prefix=model.Decode(tail);
    if(prefix.empty()||!observed.ends_with(prefix))return {};
    const auto raw=prefix+prediction;
    auto decoded=model.Tokenize(raw);
    if(decoded.size()<tail.size()+std::min<size>(allowance,10)||
       !std::equal(tail.begin(),tail.end(),decoded.begin()))return {};
    if(decoded.size()>tail.size()+allowance)decoded.resize(tail.size()+allowance);
    if(std::any_of(decoded.begin(),decoded.end(),bad))return {};
    const auto proof=model.Decode(decoded);
    if(proof.size()<=prefix.size()||!raw.starts_with(proof))return {};
    decoded.erase(decoded.begin(),decoded.begin()+tail.size());
    return decoded;
}
} // namespace strix_weave
