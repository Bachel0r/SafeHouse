#pragma once
#include "gl.h"
#include "shader_paths.h"
#include "shader_canal_glsl.h"
#include "../platform/shader_packs.h"
#ifdef CANE_VULKAN
#include "../platform/vulkan/gl_vulkan.h"
#endif
#include <algorithm>
#include <cstring>
#include <memory>
#include <string_view>

namespace slyforge::packs {
// The shader contract exposes UVs, bounded read-only samples and an RGB return value.
// Reject declarations that can change the resource layout before invoking either driver.
inline std::string source(std::string_view input, const char* file="post.frag", bool* stageLoop=nullptr) {
    size_t at=0;
    auto check=[&](bool ok,const char* why) {
        if (ok) return;
        auto line=1+std::count(input.begin(),input.begin()+at,'\n');
        throw std::runtime_error(std::string(file)+":"+std::to_string(line)+": "+why);
    };
    check(input.size()<=16384, "Shader file exceeds 16 KiB");
    constexpr std::string_view banned[] = {
        "layout","uniform","attribute","varying","buffer","shared","asm","coherent","volatile",
        "readonly","writeonly","in","out","inout","discard","main","while","for","sfLoopLimit","do","struct",
        "sampler","subroutine","frameData","caneImages","caneSamplers","sceneTexture","depthTexture",
        "caneLampData","indices","colorIndex","depthIndex","fragOutput","vertexUV","texture","texelFetch"
    };
    auto word=[](char c){ return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'; };
    auto identifier=[&](std::string_view id) {
        check(!id.starts_with("gl_") && !id.starts_with("image") && !id.starts_with("atomic") &&
                !id.starts_with("sampler") && !id.starts_with("subpass"), "Unsupported shader resource");
        for (auto k:banned) check(k!=id,"Unsupported shader keyword");
    };
    bool vertexLoop=false;
    bool& used=stageLoop ? *stageLoop : vertexLoop;
    std::string out;
    int braces=0,parens=0;
    for (size_t i=0;i<input.size();) {
        at=i;
        if (input.substr(i,2)=="//") {
            i=input.find_first_of("\r\n",i);
            if(i==input.npos) break;
            continue;
        }
        if (input.substr(i,2)=="/*") {
            auto end=input.find("*/",i+2);
            check(end!=input.npos,"Unclosed shader comment");
            for (;i<end+2;++i) out+=input[i]=='\n'?'\n':' ';
            continue;
        }
        auto ch=input[i];
        if (word(ch)) {
            auto start=i++;
            while(i<input.size()&&word(input[i])) ++i;
            auto id=input.substr(start,i-start);
            if (id=="for") {
                // One constant trip count per stage. The user's index is a
                // local copy, so even assigning to it cannot extend the loop.
                check(!used && braces>0 && !parens,"Only one bounded for loop per stage");
                used=true;
                auto skip=[&]{ while(i<input.size() && std::string_view(" \t\r\n").find(input[i])!=input.npos) ++i; };
                auto take=[&](std::string_view part) {
                    skip();
                    if (input.substr(i,part.size())!=part) return false;
                    i+=part.size();
                    return true;
                };
                auto token=[&] {
                    skip();
                    size_t first=i;
                    while (i<input.size() && word(input[i])) ++i;
                    return input.substr(first,i-first);
                };
                constexpr auto syntax="Use for (int i=0; i<4; ++i) { ... } with a literal limit of 1..8";
                check(take("(") && token()=="int",syntax);
                auto name=token();
                check(!name.empty() && !(name.front()>='0' && name.front()<='9'),syntax);
                identifier(name);
                check(take("=") && token()=="0" && take(";") && token()==name && take("<"),syntax);
                auto count=token();
                check(count.size()==1 && count[0]>='1' && count[0]<='8' && take(";"),syntax);
                check((take("++") ? token()==name : token()==name && take("++")) && take(")") && take("{"),syntax);
                check(++braces<=16,"Shader nesting limit");
                out+="for(int sfLoopLimit=0;sfLoopLimit<";
                out+=count;
                out+=";++sfLoopLimit){int ";
                out+=name;
                out+="=sfLoopLimit;";
                out.append(std::count(input.begin()+start,input.begin()+i,'\n'),'\n');
                continue;
            }
            identifier(id);
            out+=id;
            continue;
        }
        check(std::string_view(" \t\r\n.(){};,+-*/%?:=!&|<>").find(ch)!=input.npos,
                "Unsupported character or preprocessor directive");
        if(ch=='{') ++braces;
        if(ch=='}') --braces;
        if(ch=='(') ++parens;
        if(ch==')') --parens;
        check(braces>=0 && braces<=16 && parens>=0 && parens<=64,"Unbalanced shader delimiters");
        out+=ch;
        ++i;
    }
    check(!braces && !parens,"Unclosed shader block");
    return out;
}

inline bool requestsCanal(const Sources& files) {
    auto hasHelper = [](const std::string& code) {
        return code.find("sfCanalWater") != std::string::npos ||
               code.find("sfCanalMask") != std::string::npos;
    };
    return hasHelper(files.common) || hasHelper(files.fragment);
}

struct Stages { std::string vs, fs; };
inline Stages prepare(const Sources& files, bool vk) {
    std::string version=vk?"#version 450\n":"#version 330 core\n";
    std::string vs=version + (vk?"layout(location=0) out vec2 vertexUV;\n#define SF_ID gl_VertexIndex\n":
        "out vec2 vertexUV;\n#define SF_ID gl_VertexID\n");
    vs+="#line 1 1\n"+source(files.vertex,"screen.vert")+R"GLSL(
void main(){
    vec2 p=vec2((SF_ID<<1)&2,SF_ID&2);
    vertexUV=sfVertex(p);
    gl_Position=vec4(p*2.0-1.0,0.0,1.0);
}
)GLSL";
    std::string fs=version+(vk?R"GLSL(
#extension GL_EXT_nonuniform_qualifier : require
layout(location=0) in vec2 vertexUV;
layout(location=0) out vec4 fragOutput;
layout(set=0,binding=0) uniform texture2D caneImages[];
layout(set=0,binding=1) uniform sampler caneSamplers[];
layout(set=2,binding=0,std140) uniform Frame {
    layout(offset=0) uvec2 colorIndex;
    layout(offset=8) uvec2 depthIndex;
    layout(offset=16) vec4 frameData;
    layout(offset=32) mat4 clipToWorld;
    layout(offset=96) vec4 camera;
    layout(offset=112) vec4 surface;
    layout(offset=128) vec4 caneLampData[17];
};
#define sceneTexture sampler2D(caneImages[colorIndex.x],caneSamplers[colorIndex.y])
#define depthTexture sampler2D(caneImages[depthIndex.x],caneSamplers[depthIndex.y])
)GLSL":R"GLSL(
in vec2 vertexUV;
out vec4 fragOutput;
uniform sampler2D sceneTexture, depthTexture;
uniform vec4 frameData;
uniform mat4 clipToWorld;
uniform vec4 camera, surface;
uniform vec4 caneLampData[17];
)GLSL");
    fs+=R"GLSL(
#define pixel frameData.xy
#define time frameData.z
// One header followed by eight pairs of world position/radius and peak RGB.
int sfLampCount(){return int(caneLampData[0].x);}
vec4 sfLampPos(int i){
    if(i<0 || i>=sfLampCount()) return vec4(0.0);
    return caneLampData[1+2*i];
}
vec3 sfLampColor(int i){
    if(i<0 || i>=sfLampCount()) return vec3(0.0);
    return caneLampData[2+2*i].xyz;
}
vec3 sfSample(vec2 p){return texture(sceneTexture,clamp(p,pixel*0.5,1.0-pixel*0.5)).rgb;}
float sfDepth(vec2 p){return texture(depthTexture,clamp(p,pixel*0.5,1.0-pixel*0.5)).r;}
vec3 sfWorld(vec2 uv) {
    vec4 h=clipToWorld*vec4(uv*2.0-1.0,max(sfDepth(uv),1e-8),1.0);
    return h.xyz/max(h.w,1e-12);
}
)GLSL";
    fs+=pathsGLSL;
    if (requestsCanal(files)) fs+=canalGLSL;
    fs+="\n#line 1 2\n";
    bool fragmentLoop=false;
    fs+=source(files.common,"common.glsl",&fragmentLoop);
    fs+="\n#line 1 3\n";
    fs+=source(files.fragment,"post.frag",&fragmentLoop)+R"GLSL(
void main(){
    vec4 initial=texture(sceneTexture,vertexUV);
    vec3 rgb=sfPathLighting(vertexUV,sfShade(initial.rgb,vertexUV));
    if(any(isnan(rgb))||any(isinf(rgb)))rgb=initial.rgb;
    fragOutput=vec4(mix(initial.rgb,clamp(rgb,0.0,1.0),frameData.w),initial.a);
}
)GLSL";
    return {vs,fs};
}

// GLSL uses numeric source IDs. Preserve the driver's text and identify the
// source file for both "ERROR: 3:12: ..." and "3(12) : error ..." formats.
inline std::runtime_error shaderDiagnostic(const char* log, bool fragment) {
    std::string_view text=log ? log : "Compilation failed";
    text=text.substr(0,768);
    constexpr const char* names[]={"","screen.vert","common.glsl","post.frag"};
    const auto at=text.find_first_of("0123456789");
    if (at!=text.npos && at+2<text.size() && text[at]>='1' && text[at]<='3' &&
        (text[at+1]==':' || text[at+1]=='(') && text[at+2]>='0' && text[at+2]<='9') {
        auto line=text.substr(at+2);
        return std::runtime_error(std::string(names[text[at]-'0'])+":"+
            std::string(line.substr(0,line.find_first_not_of("0123456789")))+": "+std::string(text));
    }
    return std::runtime_error(std::string(fragment?"common.glsl (2), post.frag (3): ":"screen.vert (1): ")+std::string(text));
}

#ifdef CANE_VULKAN
// Resolve the shaderc C API next to the executable only, never from a mod directory.
struct Compiler {
    HMODULE dll{};
    Compiler() {
        wchar_t file[32768];
        DWORD n=GetModuleFileNameW(nullptr,file,DWORD(std::size(file)));
        if (!n || n>=std::size(file)) return;
        auto path=fs::path(file).parent_path()/"shaderc_shared.dll";
        if (plain(path,false)) dll=LoadLibraryExW(path.c_str(),nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    }
    ~Compiler(){ if(dll) FreeLibrary(dll); }
    template<class T> T api(const char* key) {
        require(dll,"Vulkan needs shaderc_shared.dll in bin");
        auto fn=GetProcAddress(dll,key);
        require(fn,"Incompatible shaderc_shared.dll");
        return reinterpret_cast<T>(fn);
    }
    std::vector<uint32_t> build(const std::string& code, int kind) {
        auto init=api<void*(*)()>("shaderc_compiler_initialize");
        auto release=api<void(*)(void*)>("shaderc_compiler_release");
        auto compile=api<void*(*)(void*,const char*,size_t,int,const char*,const char*,void*)>("shaderc_compile_into_spv");
        auto status=api<int(*)(void*)>("shaderc_result_get_compilation_status");
        auto error=api<const char*(*)(void*)>("shaderc_result_get_error_message");
        auto length=api<size_t(*)(void*)>("shaderc_result_get_length");
        auto bytes=api<const char*(*)(void*)>("shaderc_result_get_bytes");
        auto freeResult=api<void(*)(void*)>("shaderc_result_release");
        auto c=init();
        require(c,"Shader compiler unavailable");
        auto ptr=compile(c,code.data(),code.size(),kind,kind?"post.frag":"screen.vert","main",nullptr);
        release(c);
        std::unique_ptr<void,decltype(freeResult)> result(ptr,freeResult);
        require(ptr,"Compilation failed");
        if(status(ptr)) throw shaderDiagnostic(error(ptr),kind!=0);
        auto n=length(ptr);
        require(n>0 && n<=1048576 && !(n%4),"Invalid SPIR-V size");
        std::vector<uint32_t> data(n/4);
        std::memcpy(data.data(),bytes(ptr),n);
        return data;
    }
};
#endif
inline GLuint compile(const Sources& files, bool vk) {
    auto code=prepare(files,vk);
#ifdef CANE_VULKAN
    if(vk) {
        static Compiler compiler;
        auto vs=compiler.build(code.vs,0);
        auto fs=compiler.build(code.fs,1);
        auto p=CaneVk::CreatePostEffect(vs.data(),vs.size()*4,fs.data(),fs.size()*4);
        require(p,"Vulkan shader module rejected");
        return p;
    }
#endif
    GLuint p=glCreateProgram();
    require(p,"Could not create GL program");
    try {
        GLchar log[1024]{};
        GLint ok=0;
        auto stage=[&](GLenum type,const std::string& s) {
            GLuint o=glCreateShader(type);
            require(o,"Could not create GL shader");
            auto text=s.c_str();
            glShaderSource(o,1,&text,nullptr);
            glCompileShader(o);
            glGetShaderiv(o,GL_COMPILE_STATUS,&ok);
            if(ok) glAttachShader(p,o);
            else glGetShaderInfoLog(o,sizeof(log),nullptr,log);
            glDeleteShader(o);
            if(!ok) throw shaderDiagnostic(log,type==GL_FRAGMENT_SHADER);
        };
        stage(GL_VERTEX_SHADER,code.vs);
        stage(GL_FRAGMENT_SHADER,code.fs);
        glLinkProgram(p);
        glGetProgramiv(p,GL_LINK_STATUS,&ok);
        if(!ok) {
            glGetProgramInfoLog(p,sizeof(log),nullptr,log);
            throw std::runtime_error(log);
        }
        return p;
    } catch(...) { glDeleteProgram(p); throw; }
}
}
