// SPDX-License-Identifier: Apache-2.0
#include "msvc_backend.hpp"
#include "wasm_export_names.hpp"

int main(){
    const auto report=cx::msvc::diagnostics("app.cpp(5,8): error C2143: missing token\n"
        "other.cpp:9: note: see declaration\n"
        "unrelated text\n",cx::Path("/work"));
    const auto& rows=report.at("records");
    if(rows.size()!=2||report.at("unparsed").size()!=1)return 1;
    const auto& error=rows.at(0);
    if(error.at("path").get<cx::string>()!="/work/app.cpp"||error.at("code").get<cx::string>()!="C2143"||
       error.at("line").get<cx::string>()!="5"||error.at("column").get<cx::string>()!="8")return 2;
    if(rows.at(1).at("relatedTo").get<int>()!=0||rows.at(1).at("severity").get<cx::string>()!="note")return 3;
    auto names=cx::wasm_export_names(cx::Json::object(),{"ok","_x2","ok"});
    if(names.size()!=2||names[0]!="_x2"||names[1]!="ok")return 4;
    try {cx::wasm_export_names(cx::Json::object(),{"bad-name"});return 5;}
    catch(const cx::internal::Failure& e){if(e.code!="wasm")return 6;}
    return 42;
}
