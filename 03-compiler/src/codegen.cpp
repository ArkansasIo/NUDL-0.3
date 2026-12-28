
#include "nudl/codegen.hpp"
#include <algorithm>
#include <sstream>
#include <stdexcept>
#include <type_traits>
namespace nudl {
namespace {
std::string esc(const std::string& v){
 std::string o;for(unsigned char c:v){switch(c){case '\\':o+="\\\\";break;case '"':o+="\\\"";break;
 case '\n':o+="\\n";break;case '\r':o+="\\r";break;case '\t':o+="\\t";break;case '\0':o+="\\0";break;
 default:o+=(char)c;}}return o;}
std::string type_cpp(const std::string& t){
 if(t=="i8"||t=="i16"||t=="i32"||t=="i64"||t=="u8"||t=="u16"||t=="u32"||t=="u64"||t=="int"||t=="integer"||t=="Integer")return "long long";
 if(t=="f32"||t=="f64"||t=="float"||t=="double"||t=="Real")return "double";
 if(t=="bool"||t=="Bool")return "bool";
 if(t=="text"||t=="string"||t=="String")return "std::string";
 if(t=="void"||t=="Unit"||t=="any"||t=="Any")return "void";
 if(t.size()>2&&t.substr(t.size()-2)=="[]")return "std::vector<"+type_cpp(t.substr(0,t.size()-2))+">";
 return t; // struct/schema name
}
// ---------- C++ ----------
std::string cexpr(const Expr& e);
std::string ccall(const Call& c){
 auto args=[&]{std::string s;for(std::size_t i=0;i<c.args.size();++i){if(i)s+=", ";s+=cexpr(*c.args[i]);}return s;};
 const std::string& n=c.callee;
 if(n=="len"||n=="length"||n=="count"||n=="size")return "nudl_len("+args()+")";
 if(n=="str"||n=="string"||n=="format"||n=="to_string")return "nudl_str("+args()+")";
 if(n=="int"||n=="i64")return "(long long)("+cexpr(*c.args[0])+")";
 if(n=="float"||n=="f64")return "(double)("+cexpr(*c.args[0])+")";
 if(n=="abs")return "std::fabs("+args()+")";
 if(n=="sqrt"||n=="floor"||n=="ceil"||n=="round"||n=="sin"||n=="cos"||n=="tan"||n=="log"||n=="exp")
   return "std::"+n+"("+args()+")";
 if(n=="pow")return "std::pow("+args()+")";
 if(n=="min"||n=="max"){std::string s="std::"+n+"("+cexpr(*c.args[0]);
   for(std::size_t i=1;i<c.args.size();++i)s+=", "+cexpr(*c.args[i]);return s+")";}
 if(n=="push"||n=="append")return "nudl_push("+args()+")";
 if(n=="range")return "nudl_range("+args()+")";
 if(n=="sum")return "nudl_sum("+args()+")";
 if(n=="__where")throw std::runtime_error("C++ backend: 'where' filter not yet lowered (interpreter supports it)");
 if(n.rfind("regex.",0)==0)throw std::runtime_error("C++ backend: regex not yet lowered (interpreter supports it)");
 if(n.rfind("__method_",0)==0)throw std::runtime_error("C++ backend: method call not yet lowered");
 return n+"("+args()+")";
}
std::string cexpr(const Expr& e){
 return std::visit([](auto const& n)->std::string{
  using T=std::decay_t<decltype(n)>;
  if constexpr(std::is_same_v<T,Literal>){
    if(n.kind==Literal::Kind::String)return "std::string(\""+esc(n.value)+"\")";
    if(n.kind==Literal::Kind::Boolean)return n.value;
    if(n.kind==Literal::Kind::Null)return "nullptr";
    return n.value;}
  else if constexpr(std::is_same_v<T,Name>)return n.value;
  else if constexpr(std::is_same_v<T,Unary>)return "("+n.op+cexpr(*n.rhs)+")";
  else if constexpr(std::is_same_v<T,Binary>){
    std::string op=n.op;if(op=="&&"||op=="||"){}
    return "("+cexpr(*n.lhs)+" "+op+" "+cexpr(*n.rhs)+")";}
  else if constexpr(std::is_same_v<T,Call>)return ccall(n);
  else if constexpr(std::is_same_v<T,Array>){
    std::string elem="double";
    if(!n.elements.empty())if(auto* l=std::get_if<Literal>(&n.elements[0]->node)){
      if(l->kind==Literal::Kind::String)elem="std::string";
      else if(l->kind==Literal::Kind::Boolean)elem="bool";}
    std::string s="std::vector<"+elem+">{";
    for(std::size_t i=0;i<n.elements.size();++i){if(i)s+=", ";s+=cexpr(*n.elements[i]);}
    return s+"}";}
  else if constexpr(std::is_same_v<T,Index>)return cexpr(*n.object)+"["+cexpr(*n.index)+"]";
  else if constexpr(std::is_same_v<T,Member>){
    if(n.name=="length"||n.name=="count"||n.name=="size")return "nudl_len("+cexpr(*n.object)+")";
    return cexpr(*n.object)+"."+n.name;}
  else { // Record aggregate
    std::string s=n.type+"{";
    for(std::size_t i=0;i<n.fields.size();++i){if(i)s+=", ";s+="."+n.fields[i].first+" = "+cexpr(*n.fields[i].second);}
    return s+"}";}
 },e.node);}
void cstmt(std::ostringstream& out,const Stmt& st,int ind);
void cblock(std::ostringstream& out,const std::vector<StmtPtr>& b,int ind){
 for(auto const&s:b)cstmt(out,*s,ind);}
void cstmt(std::ostringstream& out,const Stmt& st,int ind){
 std::string pad(ind*4,' ');
 std::visit([&](auto const& n){
  using T=std::decay_t<decltype(n)>;
  if constexpr(std::is_same_v<T,Binding>){
    out<<pad<<(n.constant?"const auto ":"auto ")<<n.name<<" = "<<cexpr(*n.value)<<";\n";}
  else if constexpr(std::is_same_v<T,Assign>){
    std::string lhs=n.name;
    if(n.index)lhs+="["+cexpr(*n.index)+"]";
    if(!n.member.empty())lhs+="."+n.member;
    out<<pad<<lhs<<" "<<n.op<<" "<<cexpr(*n.value)<<";\n";}
  else if constexpr(std::is_same_v<T,Return>){
    if(auto* l=std::get_if<Literal>(&n.value->node);l&&l->kind==Literal::Kind::Null)out<<pad<<"return;\n";
    else out<<pad<<"return "<<cexpr(*n.value)<<";\n";}
  else if constexpr(std::is_same_v<T,ExprStmt>){
    if(auto* c=std::get_if<Call>(&n.value->node);c&&(c->callee=="print"||c->callee=="println"||c->callee=="output")){
      for(std::size_t i=0;i<c->args.size();++i){
        if(i)out<<pad<<"std::cout << ' ';\n";
        out<<pad<<"nudl_print("<<cexpr(*c->args[i])<<");\n";}
      out<<pad<<"std::cout << std::endl;\n";}
    else out<<pad<<cexpr(*n.value)<<";\n";}
  else if constexpr(std::is_same_v<T,If>){
    out<<pad<<"if ("<<cexpr(*n.condition)<<") {\n";cblock(out,n.then_branch,ind+1);out<<pad<<"}";
    if(!n.else_branch.empty()){out<<" else {\n";cblock(out,n.else_branch,ind+1);out<<pad<<"}";}
    out<<"\n";}
  else if constexpr(std::is_same_v<T,While>){
    out<<pad<<"while ("<<cexpr(*n.condition)<<") {\n";cblock(out,n.body,ind+1);out<<pad<<"}\n";}
  else if constexpr(std::is_same_v<T,For>){
    out<<pad<<"for (auto "<<n.var<<" : "<<cexpr(*n.iterable)<<") {\n";cblock(out,n.body,ind+1);out<<pad<<"}\n";}
  else if constexpr(std::is_same_v<T,Break>){out<<pad<<"break;\n";}
  else if constexpr(std::is_same_v<T,Continue>){out<<pad<<"continue;\n";}
 },st.node);}
std::string gen_cpp(const Program& p){
 std::ostringstream out;
 out<<"// Generated by nudlc (Noodle / NUDL 0.3)\n"
    <<"#include <cmath>\n#include <iostream>\n#include <string>\n#include <vector>\n#include <algorithm>\n\n"
    <<"template<class T> long long nudl_len(const T& v){return (long long)v.size();}\n"
    <<"inline std::string nudl_str(const std::string& s){return s;}\n"
    <<"template<class T> std::string nudl_str(T v){return std::to_string(v);}\n"
    <<"inline void nudl_print(const std::string& s){std::cout<<s;}\n"
    <<"inline void nudl_print(bool b){std::cout<<(b?\"true\":\"false\");}\n"
    <<"template<class T> void nudl_print(const std::vector<T>& v){std::cout<<\"[\";for(std::size_t i=0;i<v.size();++i){if(i)std::cout<<\", \";nudl_print(v[i]);}std::cout<<\"]\";}\n"
    <<"template<class T> void nudl_print(T v){std::cout<<v;}\n"
    <<"template<class T,class U> auto nudl_push(T& v,U x){v.push_back(x);return v;}\n"
    <<"inline std::vector<long long> nudl_range(long long b){std::vector<long long> v;for(long long i=0;i<b;++i)v.push_back(i);return v;}\n"
    <<"inline std::vector<long long> nudl_range(long long a,long long b){std::vector<long long> v;for(long long i=a;i<b;++i)v.push_back(i);return v;}\n"
    <<"template<class T> auto nudl_sum(const std::vector<T>& v){T s{};for(auto&e:v)s+=e;return s;}\n\n";
 for(auto const&td:p.types){
   out<<"struct "<<td.name<<" {\n";
   for(auto const&fd:td.fields){
     out<<"    "<<type_cpp(fd.type)<<" "<<fd.name;
     if(fd.default_value)out<<" = "<<cexpr(*fd.default_value);
     out<<";\n";}
   out<<"};\n\n";}
 for(auto const&dd:p.data){
   out<<"std::vector<"<<dd.type<<"> "<<dd.name<<" = {\n";
   for(auto const&row:dd.rows){
     out<<"    "<<dd.type<<"{";
     for(std::size_t i=0;i<row.size();++i){if(i)out<<", ";out<<"."<<row[i].first<<" = "<<cexpr(*row[i].second);}
     out<<"},\n";}
   out<<"};\n\n";}
 bool has_main=false;
 for(auto const&fn:p.functions){
   if(fn.name=="main")has_main=true;
   if(fn.body.empty())continue;
   std::string rt=(fn.name=="main")?"int":type_cpp(fn.return_type);
   if(rt=="void"&&fn.return_type!="void"&&fn.return_type!="Unit"&&fn.return_type!="any")rt="auto";
   out<<rt<<" "<<fn.name<<"(";
   for(std::size_t i=0;i<fn.params.size();++i){if(i)out<<", ";
     std::string pt=type_cpp(fn.params[i].type);if(pt=="void")pt="auto";
     out<<pt<<" "<<fn.params[i].name;}
   out<<") {\n";cblock(out,fn.body,1);
   bool has_ret=!fn.body.empty()&&std::holds_alternative<Return>(fn.body.back()->node);
   if(fn.name=="main"&&!has_ret)out<<"    return 0;\n";
   out<<"}\n\n";}
 if(!has_main){
   out<<"int main() {\n";cblock(out,p.statements,1);out<<"    return 0;\n}\n";}
 else if(!p.statements.empty()){
   // top-level statements run before main via a wrapper is not possible; emit as init fn note
   out<<"// NOTE: top-level statements exist alongside main(); interpreter runs them first.\n";
   out<<"struct NudlTopLevel { NudlTopLevel(){\n";cblock(out,p.statements,1);out<<"} } nudl_top_level;\n";}
 return out.str();}
// ---------- Python / JavaScript (shared shape) ----------
struct ScriptGen{ bool js;
 std::string expr(const Expr& e){
  return std::visit([&](auto const& n)->std::string{
   using T=std::decay_t<decltype(n)>;
   if constexpr(std::is_same_v<T,Literal>){
     if(n.kind==Literal::Kind::String)return "\""+esc(n.value)+"\"";
     if(n.kind==Literal::Kind::Boolean)return js?n.value:(n.value=="true"?"True":"False");
     if(n.kind==Literal::Kind::Null)return js?"null":"None";
     return n.value;}
   else if constexpr(std::is_same_v<T,Name>)return n.value;
   else if constexpr(std::is_same_v<T,Unary>){
     if(n.op=="!")return js?"(!"+expr(*n.rhs)+")":"(not "+expr(*n.rhs)+")";
     return "("+n.op+expr(*n.rhs)+")";}
   else if constexpr(std::is_same_v<T,Binary>){
     std::string op=n.op;
     if(!js){if(op=="&&")op="and";else if(op=="||")op="or";}
     return "("+expr(*n.lhs)+" "+op+" "+expr(*n.rhs)+")";}
   else if constexpr(std::is_same_v<T,Call>){
     std::string name=n.callee;
     if(name=="print"||name=="println"||name=="output")name=js?"console.log":"print";
     else if(name=="len"||name=="length"||name=="count"||name=="size"){
       if(js)return "("+expr(*n.args[0])+".length)";
       name="len";}
     else if(name=="str"||name=="string"||name=="format")name=js?"String":"str";
     else if(name=="int")name=js?"Math.trunc":"int";
     else if(name=="float")name=js?"Number":"float";
     else if(name=="range"&&js)return "nudl_range("+join(n)+")";
     else if(name=="push"||name=="append"){
       if(js)return "("+expr(*n.args[0])+".push("+expr(*n.args[1])+"), "+expr(*n.args[0])+")";
       return "nudl_push("+join(n)+")";}
     else if(name=="__where")throw std::runtime_error("script backend: 'where' not yet lowered");
     return name+"("+join(n)+")";}
   else if constexpr(std::is_same_v<T,Array>){
     std::string s="[";for(std::size_t i=0;i<n.elements.size();++i){if(i)s+=", ";s+=expr(*n.elements[i]);}return s+"]";}
   else if constexpr(std::is_same_v<T,Index>)return expr(*n.object)+"["+expr(*n.index)+"]";
   else if constexpr(std::is_same_v<T,Member>){
     if(js)return expr(*n.object)+"."+n.name;
     return expr(*n.object)+"[\""+n.name+"\"]";}
   else {
     std::string s=js?"{":"{";
     for(std::size_t i=0;i<n.fields.size();++i){if(i)s+=", ";
       s+=js?(n.fields[i].first+": "+expr(*n.fields[i].second)):("\""+n.fields[i].first+"\": "+expr(*n.fields[i].second));}
     return s+"}";}
  },e.node);}
 std::string join(const Call& c){std::string s;for(std::size_t i=0;i<c.args.size();++i){if(i)s+=", ";s+=expr(*c.args[i]);}return s;}
 void stmt(std::ostringstream& out,const Stmt& st,int ind){
  std::string pad(ind*(js?2:4),' ');std::string semi=js?";":"";
  std::visit([&](auto const& n){
   using T=std::decay_t<decltype(n)>;
   if constexpr(std::is_same_v<T,Binding>){
     out<<pad<<(js?(n.constant?"const ":"let "):"")<<n.name<<" = "<<expr(*n.value)<<semi<<"\n";}
   else if constexpr(std::is_same_v<T,Assign>){
     std::string lhs=n.name;if(n.index)lhs+="["+expr(*n.index)+"]";
     if(!n.member.empty())lhs+=js?("."+n.member):("[\""+n.member+"\"]");
     out<<pad<<lhs<<" "<<n.op<<" "<<expr(*n.value)<<semi<<"\n";}
   else if constexpr(std::is_same_v<T,Return>){out<<pad<<"return "<<expr(*n.value)<<semi<<"\n";}
   else if constexpr(std::is_same_v<T,ExprStmt>){out<<pad<<expr(*n.value)<<semi<<"\n";}
   else if constexpr(std::is_same_v<T,If>){
     if(js){out<<pad<<"if ("<<expr(*n.condition)<<") {\n";block(out,n.then_branch,ind+1);out<<pad<<"}";
       if(!n.else_branch.empty()){out<<" else {\n";block(out,n.else_branch,ind+1);out<<pad<<"}";}out<<"\n";}
     else{out<<pad<<"if "<<expr(*n.condition)<<":\n";block_or_pass(out,n.then_branch,ind+1);
       if(!n.else_branch.empty()){out<<pad<<"else:\n";block_or_pass(out,n.else_branch,ind+1);}}}
   else if constexpr(std::is_same_v<T,While>){
     if(js){out<<pad<<"while ("<<expr(*n.condition)<<") {\n";block(out,n.body,ind+1);out<<pad<<"}\n";}
     else{out<<pad<<"while "<<expr(*n.condition)<<":\n";block_or_pass(out,n.body,ind+1);}}
   else if constexpr(std::is_same_v<T,For>){
     if(js){out<<pad<<"for (const "<<n.var<<" of "<<expr(*n.iterable)<<") {\n";block(out,n.body,ind+1);out<<pad<<"}\n";}
     else{out<<pad<<"for "<<n.var<<" in "<<expr(*n.iterable)<<":\n";block_or_pass(out,n.body,ind+1);}}
   else if constexpr(std::is_same_v<T,Break>){out<<pad<<"break"<<semi<<"\n";}
   else if constexpr(std::is_same_v<T,Continue>){out<<pad<<"continue"<<semi<<"\n";}
  },st.node);}
 void block(std::ostringstream& out,const std::vector<StmtPtr>& b,int ind){for(auto const&s:b)stmt(out,*s,ind);}
 void block_or_pass(std::ostringstream& out,const std::vector<StmtPtr>& b,int ind){
   if(b.empty()){out<<std::string(ind*4,' ')<<"pass\n";return;}block(out,b,ind);}
 std::string gen(const Program& p){
  std::ostringstream out;
  out<<(js?"// Generated by nudlc (Noodle / NUDL 0.3)\nfunction nudl_range(b){const v=[];for(let i=0;i<b;i++)v.push(i);return v;}\n\n"
          :"# Generated by nudlc (Noodle / NUDL 0.3)\nimport math\nsqrt=math.sqrt;floor=math.floor;ceil=math.ceil;sin=math.sin;cos=math.cos;tan=math.tan\ndef nudl_push(v,x):\n    v.append(x);return v\n\n");
  for(auto const&dd:p.data){
    out<<(js?"const ":"")<<dd.name<<" = [\n";
    for(auto const&row:dd.rows){out<<"  {";
      for(std::size_t i=0;i<row.size();++i){if(i)out<<", ";
        out<<(js?row[i].first:("\""+row[i].first+"\""))<<": "<<expr(*row[i].second);}
      out<<"},\n";}
    out<<"]"<<(js?";":"")<<"\n\n";}
  bool has_main=false;
  for(auto const&fn:p.functions){
    if(fn.body.empty())continue;if(fn.name=="main")has_main=true;
    if(js){out<<"function "<<fn.name<<"(";
      for(std::size_t i=0;i<fn.params.size();++i){if(i)out<<", ";out<<fn.params[i].name;}
      out<<") {\n";block(out,fn.body,1);out<<"}\n\n";}
    else{out<<"def "<<fn.name<<"(";
      for(std::size_t i=0;i<fn.params.size();++i){if(i)out<<", ";out<<fn.params[i].name;}
      out<<"):\n";block_or_pass(out,fn.body,1);out<<"\n";}}
  block(out,p.statements,0);
  if(has_main)out<<(js?"main();\n":"main()\n");
  return out.str();}
};
} // namespace
std::string target_name(TargetLanguage t){
 switch(t){case TargetLanguage::Cpp:return "cpp";case TargetLanguage::C:return "c";
 case TargetLanguage::Rust:return "rust";case TargetLanguage::Python:return "python";
 case TargetLanguage::JavaScript:return "javascript";case TargetLanguage::TypeScript:return "typescript";
 case TargetLanguage::CSharp:return "csharp";case TargetLanguage::Java:return "java";
 case TargetLanguage::Swift:return "swift";}return "unknown";}
std::string generate_source(const Program& p,const CodegenOptions& o){
 switch(o.target){
  case TargetLanguage::Cpp:return gen_cpp(p);
  case TargetLanguage::Python:{ScriptGen g{false};return g.gen(p);}
  case TargetLanguage::JavaScript:{ScriptGen g{true};return g.gen(p);}
  default:throw std::runtime_error("target '"+target_name(o.target)+"' is registered but not implemented yet; implemented: cpp, python, javascript (interpreter: --run)");}
}
}
