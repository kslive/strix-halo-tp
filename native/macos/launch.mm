// Client for the paired OMP profile. Build with Apple clang++ and Foundation.
#import <Foundation/Foundation.h>
#include <mach-o/dyld.h>
#include <crt_externs.h>
#include <sys/stat.h>
#include <unistd.h>
#include <algorithm>
#include <filesystem>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using std::string;
static void check(bool valid) {
    if (!valid) throw std::runtime_error("invalid launcher input");
}
static bool file_owned(const fs::path& file) {
    struct stat s{};
    return lstat(file.c_str(), &s) == 0 && S_ISREG(s.st_mode)
        && s.st_uid == getuid() && !(s.st_mode & 0022);
}
static string model_alias(const string &spec) {
    static const std::map<string,string> aliases {
        {"qwen-fast","qwen-fast-pair"}, {"qwen-quality","qwen-quality-pair"},
        {"glm","glm-pair"}, {"qwen-27b","qwen-27b-pair"},
        {"glimmer","glimmer-pair"}, {"qwen4-gufo","qwen4-gufo-pair"},
        {"qwen4-uncensored","qwen4-uncensored-pair"},
        {"qwen-fast-pair-1m","qwen-fast-pair"}, {"qwen-27b-pair-1m","qwen-27b-pair"}
    };
    bool station = spec.starts_with("station/");
    auto entry = aliases.find(station ? spec.substr(8) : spec);
    return entry == aliases.end() ? spec : (station ? "station/" : "") + entry->second;
}
static string string_value(id v) {
    check([v isKindOfClass:[NSString class]] && [(NSString *)v length] > 0);
    const char* s = [(NSString *)v UTF8String];
    check(s && strlen(s)==[(NSString *)v lengthOfBytesUsingEncoding:NSUTF8StringEncoding]);
    return string(s);
}
static std::vector<char*> pointers(std::vector<string>& items) {
    std::vector<char*> result;
    result.reserve(items.size()+1);
    for (auto& s : items) result.push_back(s.data());
    result.push_back(nullptr);
    return result;
}
static string trim(const string& s) {
    const auto first = s.find_first_not_of(" \n\t\r\f\v");
    if (first == string::npos) return "";
    return s.substr(first, s.find_last_not_of(" \n\t\r\f\v") - first + 1);
}
static void proxy_bypass(std::map<string,string>& env,const string& host) {
    std::set<string> used;
    string joined;
    auto add = [&](const string& s){
        if(!s.empty() && used.insert(s).second) {
            if(!joined.empty()) joined += ",";
            joined += s;
        }
    };
    for (auto key : {"NO_PROXY","no_proxy"}) {
        const auto& text = env[key];
        for (size_t pos=0;;) {
            size_t end=text.find(',',pos);
            add(trim(text.substr(pos,end-pos)));
            if(end==string::npos) break;
            pos=end+1;
        }
    }
    add(host);
    if(host.find(':')!=string::npos) add("["+host+"]");
    for(auto local:{"localhost","127.0.0.1","::1"}) add(local);
    env["NO_PROXY"]=env["no_proxy"]=joined;
}
static void launch(int argc,char **argv) {
    std::vector<char> self(4096);
    uint32_t len=uint32_t(self.size());
    if(_NSGetExecutablePath(self.data(),&len)) {
        self.resize(len);
        check(!_NSGetExecutablePath(self.data(),&len));
    }
    fs::path root=fs::canonical(self.data()).parent_path();
    auto file=root/"launch.json";
    check(file_owned(file)&&fs::file_size(file)<=65536);
    NSData *data=[NSData dataWithContentsOfFile:[NSString stringWithUTF8String:file.c_str()]];
    check(data!=nil);
    id obj=[NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
    check([obj isKindOfClass:[NSDictionary class]]);
    NSDictionary *conf=obj;
    string command=string_value(conf[@"command"]);
    check(fs::path(command).is_absolute() && access(command.c_str(),X_OK)==0);
    check(!fs::equivalent(command,self.data()));
    string url=string_value(conf[@"baseUrl"]);
    NSURLComponents *parts=[NSURLComponents componentsWithString:[NSString stringWithUTF8String:url.c_str()]];
    check(parts && !parts.user && !parts.password &&
        ([parts.scheme.lowercaseString isEqualToString:@"http"] ||
         [parts.scheme.lowercaseString isEqualToString:@"https"]));
    string host=string_value(parts.host.lowercaseString);
    if(host.front()=='['&&host.back()==']') host=host.substr(1,host.size()-2);
    check(!host.empty() && host.find_first_of(",\n\r\t /")==string::npos);

    // Every model in this catalog is paired. Single-model context publications
    // are intentionally ignored. Deployment validates the paired catalog.
    std::map<string,string> env;
    static constexpr const char* prefixes[]={
        "ANTHROPIC_", "OPENAI_", "GEMINI_", "DEEPSEEK_", "OPENROUTER_",
        "MISTRAL_", "KIMI_", "MOONSHOT_", "GROQ_", "XAI_", "TOGETHER_",
        "FIREWORKS_", "AI_GATEWAY_", "OMP_", "PI_"
    };
    for(char **e=*_NSGetEnviron();*e;e++) {
        string pair=*e;
        size_t eq=pair.find('=');
        if(eq==string::npos||eq==0) continue;
        string key=pair.substr(0,eq);
        if(std::none_of(std::begin(prefixes), std::end(prefixes),
                       [&](const char* start){ return key.starts_with(start); }))
            env[key]=pair.substr(eq+1);
    }
    fs::path home=env.at("HOME");
    check(home.is_absolute());
    proxy_bypass(env,host);
    env["PI_CONFIG_DIR"]=(root/"runtime").lexically_relative(home).string();
    env["PI_CODING_AGENT_DIR"]=(root/"home/.omp/agent").string();
    std::vector<string> vars;
    for(const auto &[k,v]:env) vars.push_back(k+"="+v);
    std::vector<string> args{command};
    bool flags=true;
    for(int i=1;i<argc;i++) {
        string token=argv[i];
        if(token=="--") flags=false;
        if(flags && token=="--model" && i+1<argc) {
            args.push_back(token);
            token=model_alias(argv[++i]);
        } else if(flags && token.starts_with("--model=")) {
            token="--model="+model_alias(token.substr(8));
        }
        args.push_back(token);
    }
    auto av=pointers(args), ev=pointers(vars);
    execve(command.c_str(),av.data(),ev.data());
    throw std::runtime_error("execve failed");
}
int main(int argc,char **argv) {
    @autoreleasepool {
        @try {
            try {launch(argc,argv);} catch(...) {}
        } @catch(NSException *) {}
        fputs("OMP station client could not start. Check the local profile and executable.\n",stderr);
        return 126;
    }
}
