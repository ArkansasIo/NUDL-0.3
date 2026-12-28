#include "nudl/codegen.hpp"
#include "nudl/interpreter.hpp"
#include "nudl/lexer.hpp"
#include "nudl/parser.hpp"
#include <cmath>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
using namespace nudl;
static const char* VERSION="nudlc 0.3.1 (Noodle / NUDL)";
static void usage(){
 std::cout<<VERSION<<"\n"
 "usage:\n"
 "  nudlc <file.nudl> --run              run with the interpreter (main() or top-level)\n"
 "  nudlc <file.nudl> --check            parse + report diagnostics only\n"
 "  nudlc <file.nudl> [--target cpp|python|javascript] [--emit out]\n"
 "  nudlc -e '<code>' --run              run a snippet\n"
 "  nudlc - --run                        read program from stdin\n"
 "  nudlc --help | --version\n"
 "exit: 0 ok, 1 source/runtime error, 2 usage/io error; --run exits with main()'s numeric return\n";}
static TargetLanguage target_of(const std::string& s){
 if(s=="cpp"||s=="c++")return TargetLanguage::Cpp;
 if(s=="c")return TargetLanguage::C;
 if(s=="rust")return TargetLanguage::Rust;
 if(s=="python"||s=="py")return TargetLanguage::Python;
 if(s=="js"||s=="javascript")return TargetLanguage::JavaScript;
 if(s=="ts"||s=="typescript")return TargetLanguage::TypeScript;
 if(s=="csharp"||s=="cs")return TargetLanguage::CSharp;
 if(s=="java")return TargetLanguage::Java;
 if(s=="swift")return TargetLanguage::Swift;
 throw std::runtime_error("unknown target: "+s);}
int main(int argc,char**argv){
 if(argc<2){usage();return 2;}
 std::string first=argv[1];
 if(first=="--help"||first=="-h"){usage();return 0;}
 if(first=="--version"||first=="-V"){std::cout<<VERSION<<"\n";return 0;}
 std::string file,source,target_name_arg="cpp",output;
 bool run=false,check=false,tokens=false;
 int i=1;
 if(first=="-e"){
   if(argc<3){std::cerr<<"nudlc: -e needs code\n";return 2;}
   source=argv[2];file="<snippet>";i=3;
 } else { file=first;i=2; }
 for(;i<argc;i++){std::string a=argv[i];
   if(a=="--run"||a=="run")run=true;
   else if(a=="--check"||a=="check")check=true;
   else if(a=="--tokens")tokens=true;
   else if(a=="--target"&&i+1<argc)target_name_arg=argv[++i];
   else if(a.rfind("--target=",0)==0)target_name_arg=a.substr(9);
   else if(a=="--emit"&&i+1<argc)output=argv[++i];
   else if(a.rfind("--emit=",0)==0)output=a.substr(7);
   else if(a=="-o"&&i+1<argc)output=argv[++i];
   else{std::cerr<<"nudlc: unknown option "<<a<<"\n";usage();return 2;}}
 if(source.empty()){
   if(file=="-"){std::stringstream ss;ss<<std::cin.rdbuf();source=ss.str();file="<stdin>";}
   else{std::ifstream f(file);if(!f){std::cerr<<"nudlc: cannot open "<<file<<"\n";return 2;}
     std::stringstream ss;ss<<f.rdbuf();source=ss.str();}}
 auto toks=lex(source);
 if(tokens){for(auto const&t:toks)std::cout<<t.line<<":"<<t.column<<" "<<token_kind_name(t.kind)<<" "<<t.text<<"\n";return 0;}
 // unknown tokens are errors with locations
 Diagnostics d;
 for(auto const&t:toks)if(t.kind==TokenKind::Unknown)d.error(t,"unexpected character '"+t.text+"'");
 Parser p(std::move(toks),d);auto program=p.parse();
 if(!d.ok()){for(auto&e:d.errors())std::cerr<<file<<":"<<e.line<<":"<<e.column<<": error: "<<e.message<<"\n";return 1;}
 if(check){std::cout<<file<<": OK ("<<program->functions.size()<<" functions, "
   <<program->types.size()<<" types, "<<program->data.size()<<" datasets, "
   <<program->statements.size()<<" top-level statements)\n";return 0;}
 try{
   if(run){
     Interpreter vm(*program);auto result=vm.run();
     if(auto num=std::get_if<double>(&result.data)){
       long long code=(long long)std::llround(*num);
       return (code<0||code>125)?1:(int)code;}
     return 0;}
   auto generated=generate_source(*program,{target_of(target_name_arg)});
   if(output.empty())std::cout<<generated;
   else{std::ofstream out(output);if(!out){std::cerr<<"nudlc: cannot write "<<output<<"\n";return 2;}out<<generated;}
 }catch(const std::exception& e){
   std::cerr<<file<<": "<<(run?"runtime":"code generation")<<" error: "<<e.what()<<"\n";return 1;}
 return 0;
}
