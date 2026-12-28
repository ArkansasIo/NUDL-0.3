#include "nudl/interpreter.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <regex>
#include <sstream>
#include <stdexcept>
namespace nudl {
static RuntimeValue num(double d){return RuntimeValue{d};}
static RuntimeValue str(std::string s){return RuntimeValue{std::move(s)};}
static RuntimeValue boolean(bool b){return RuntimeValue{b};}
static RuntimeValue nullv(){return RuntimeValue{std::monostate{}};}
Interpreter::Interpreter(const Program& p):program_(p){scopes_.push_back({});}
double Interpreter::number(const RuntimeValue&v){
 if(auto p=std::get_if<double>(&v.data))return *p;
 if(auto p=std::get_if<bool>(&v.data))return *p?1.0:0.0;
 if(auto p=std::get_if<std::string>(&v.data)){try{return std::stod(*p);}catch(...){}}
 throw std::runtime_error("expected numeric value, got "+runtime_value_to_string(v));}
bool Interpreter::truthy(const RuntimeValue&v)const{
 if(std::holds_alternative<std::monostate>(v.data))return false;
 if(auto p=std::get_if<bool>(&v.data))return *p;
 if(auto p=std::get_if<double>(&v.data))return *p!=0.0;
 if(auto p=std::get_if<std::string>(&v.data))return !p->empty();
 if(auto p=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data))return !(*p)->empty();
 return true;}
Interpreter::Slot* Interpreter::lookup(const std::string&n){
 for(auto it=scopes_.rbegin();it!=scopes_.rend();++it){auto f=it->find(n);if(f!=it->end())return &f->second;}
 return nullptr;}
const Function* Interpreter::find_function(const std::string&n)const{
 for(auto const&f:program_.functions)if(f.name==n&&!f.body.empty())return &f;return nullptr;}
RuntimeValue Interpreter::eval(const Expr&e){
 if(++steps_>200000000LL)throw std::runtime_error("step limit exceeded (possible infinite loop)");
 return std::visit([&](auto const&x)->RuntimeValue{
  using T=std::decay_t<decltype(x)>;
  if constexpr(std::is_same_v<T,Literal>){
   if(x.kind==Literal::Kind::Number)return num(std::stod(x.value));
   if(x.kind==Literal::Kind::Boolean)return boolean(x.value=="true");
   if(x.kind==Literal::Kind::String)return str(x.value);
   return nullv();}
  else if constexpr(std::is_same_v<T,Name>){
   if(auto s=lookup(x.value))return s->value;
   if(x.value=="pi")return num(3.141592653589793);
   if(x.value=="e")return num(2.718281828459045);
   throw std::runtime_error("undefined name: "+x.value);}
  else if constexpr(std::is_same_v<T,Unary>){
   auto v=eval(*x.rhs);
   if(x.op=="-")return num(-number(v));
   if(x.op=="!")return boolean(!truthy(v));
   return nullv();}
  else if constexpr(std::is_same_v<T,Binary>){return eval_binary(x);}
  else if constexpr(std::is_same_v<T,Call>){return eval_call(x);}
  else if constexpr(std::is_same_v<T,Array>){
   auto a=std::make_shared<RuntimeArray>();for(auto const&el:x.elements)a->push_back(eval(*el));return RuntimeValue{a};}
  else if constexpr(std::is_same_v<T,Index>){
   auto o=eval(*x.object);auto ix=eval(*x.index);
   if(auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&o.data)){
     long long i=(long long)number(ix);if(i<0)i+=(long long)(*a)->size();
     if(i<0||i>=(long long)(*a)->size())throw std::runtime_error("array index out of range: "+std::to_string(i));
     return (**a)[(std::size_t)i];}
   if(auto s=std::get_if<std::string>(&o.data)){
     long long i=(long long)number(ix);if(i<0)i+=(long long)s->size();
     if(i<0||i>=(long long)s->size())throw std::runtime_error("string index out of range");
     return str(std::string(1,(*s)[(std::size_t)i]));}
   if(auto r=std::get_if<std::shared_ptr<RuntimeRecord>>(&o.data)){
     auto f=(*r)->fields.find(runtime_value_to_string(ix));
     if(f==(*r)->fields.end())throw std::runtime_error("no field "+runtime_value_to_string(ix));
     return f->second;}
   throw std::runtime_error("value is not indexable");}
  else if constexpr(std::is_same_v<T,Member>){
   // dataset.length etc.
   if(x.name=="length"||x.name=="count"||x.name=="size"){
     auto o=eval(*x.object);
     if(auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&o.data))return num((double)(*a)->size());
     if(auto s=std::get_if<std::string>(&o.data))return num((double)s->size());}
   auto o=eval(*x.object);
   if(auto r=std::get_if<std::shared_ptr<RuntimeRecord>>(&o.data)){
     auto f=(*r)->fields.find(x.name);
     if(f==(*r)->fields.end())throw std::runtime_error("record "+(*r)->type+" has no field '"+x.name+"'");
     return f->second;}
   if(auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&o.data)){
     auto out=std::make_shared<RuntimeArray>();
     for(auto&e:**a){auto r=std::get_if<std::shared_ptr<RuntimeRecord>>(&e.data);
       if(!r)throw std::runtime_error("field projection ."+x.name+" on non-record element");
       auto f=(*r)->fields.find(x.name);
       if(f==(*r)->fields.end())throw std::runtime_error("record has no field '"+x.name+"'");
       out->push_back(f->second);}
     return RuntimeValue{out};}
   throw std::runtime_error("member access ."+x.name+" on non-record value");}
  else { // Record
   auto r=std::make_shared<RuntimeRecord>();r->type=x.type;
   for(auto const&f:x.fields)r->fields[f.first]=eval(*f.second);
   // fill schema/struct defaults + required check
   for(auto const&td:program_.types)if(td.name==x.type){
     for(auto const&fd:td.fields){
       if(!r->fields.count(fd.name)){
         if(fd.default_value)r->fields[fd.name]=eval(*fd.default_value);
         else if(fd.required)throw std::runtime_error("missing required field '"+fd.name+"' for "+x.type);}}}
   return RuntimeValue{r};}
 },e.node);}
RuntimeValue Interpreter::eval_binary(const Binary&b){
 if(b.op=="&&"){auto l=eval(*b.lhs);if(!truthy(l))return boolean(false);return boolean(truthy(eval(*b.rhs)));}
 if(b.op=="||"){auto l=eval(*b.lhs);if(truthy(l))return boolean(true);return boolean(truthy(eval(*b.rhs)));}
 auto l=eval(*b.lhs),r=eval(*b.rhs);
 if(b.op=="+"){
   auto ls=std::get_if<std::string>(&l.data),rs=std::get_if<std::string>(&r.data);
   if(ls||rs)return str(runtime_value_to_string(l)+runtime_value_to_string(r));
   auto la=std::get_if<std::shared_ptr<RuntimeArray>>(&l.data),ra=std::get_if<std::shared_ptr<RuntimeArray>>(&r.data);
   if(la&&ra){auto a=std::make_shared<RuntimeArray>(**la);a->insert(a->end(),(*ra)->begin(),(*ra)->end());return RuntimeValue{a};}
   return num(number(l)+number(r));}
 if(b.op=="-")return num(number(l)-number(r));
 if(b.op=="*"){
   if(auto ls=std::get_if<std::string>(&l.data)){std::string o;for(long long i=0;i<(long long)number(r);++i)o+=*ls;return str(o);}
   return num(number(l)*number(r));}
 if(b.op=="/"){double d=number(r);if(d==0)throw std::runtime_error("division by zero");return num(number(l)/d);}
 if(b.op=="%"){double d=number(r);if(d==0)throw std::runtime_error("modulo by zero");
   double a=number(l);double m=std::fmod(a,d);if(m!=0&&((m<0)!=(d<0)))m+=d;return num(m);}
 if(b.op=="==")return boolean(runtime_value_to_string(l)==runtime_value_to_string(r));
 if(b.op=="!=")return boolean(runtime_value_to_string(l)!=runtime_value_to_string(r));
 auto ls=std::get_if<std::string>(&l.data),rs=std::get_if<std::string>(&r.data);
 if(ls&&rs){if(b.op=="<")return boolean(*ls<*rs);if(b.op=="<=")return boolean(*ls<=*rs);
   if(b.op==">")return boolean(*ls>*rs);if(b.op==">=")return boolean(*ls>=*rs);}
 if(b.op=="<")return boolean(number(l)<number(r));
 if(b.op=="<=")return boolean(number(l)<=number(r));
 if(b.op==">")return boolean(number(l)>number(r));
 if(b.op==">=")return boolean(number(l)>=number(r));
 throw std::runtime_error("unknown operator: "+b.op);}
RuntimeValue Interpreter::eval_call(const Call&c){
 const std::string& n=c.callee;
 auto arg=[&](std::size_t i)->RuntimeValue{
   if(i>=c.args.size())throw std::runtime_error(n+": missing argument "+std::to_string(i+1));
   return eval(*c.args[i]);};
 if(n=="print"||n=="println"||n=="output"){
   for(std::size_t i=0;i<c.args.size();++i){if(i)std::cout<<" ";std::cout<<runtime_value_to_string(arg(i));}
   std::cout<<"\n";return nullv();}
 if(n=="len"||n=="length"||n=="count"||n=="size"){
   auto v=arg(0);
   if(auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data))return num((double)(*a)->size());
   if(auto s=std::get_if<std::string>(&v.data))return num((double)s->size());
   throw std::runtime_error(n+": expected array or string");}
 if(n=="str"||n=="string"||n=="format"||n=="to_string")return str(runtime_value_to_string(arg(0)));
 if(n=="int"||n=="i64"||n=="integer")return num((double)(long long)number(arg(0)));
 if(n=="float"||n=="f64"||n=="number")return num(number(arg(0)));
 if(n=="bool")return boolean(truthy(arg(0)));
 if(n=="type"){auto v=arg(0);
   if(std::holds_alternative<double>(v.data))return str("number");
   if(std::holds_alternative<bool>(v.data))return str("bool");
   if(std::holds_alternative<std::string>(v.data))return str("string");
   if(std::holds_alternative<std::shared_ptr<RuntimeArray>>(v.data))return str("array");
   if(auto r=std::get_if<std::shared_ptr<RuntimeRecord>>(&v.data))return str((*r)->type);
   return str("null");}
 if(n=="abs")return num(std::fabs(number(arg(0))));
 if(n=="sqrt"){double v=number(arg(0));if(v<0)throw std::runtime_error("sqrt of negative");return num(std::sqrt(v));}
 if(n=="pow")return num(std::pow(number(arg(0)),number(arg(1))));
 if(n=="floor")return num(std::floor(number(arg(0))));
 if(n=="ceil")return num(std::ceil(number(arg(0))));
 if(n=="round")return num(std::round(number(arg(0))));
 if(n=="sin")return num(std::sin(number(arg(0))));
 if(n=="cos")return num(std::cos(number(arg(0))));
 if(n=="tan")return num(std::tan(number(arg(0))));
 if(n=="log")return num(std::log(number(arg(0))));
 if(n=="exp")return num(std::exp(number(arg(0))));
 if(n=="min"||n=="max"){double best=number(arg(0));
   for(std::size_t i=1;i<c.args.size();++i)best=(n=="min")?std::min(best,number(arg(i))):std::max(best,number(arg(i)));
   return num(best);}
 if(n=="gcd"||n=="lcm"){long long a=std::llabs((long long)number(arg(0))),b=std::llabs((long long)number(arg(1)));
   long long x=a,y=b;while(y){long long t=x%y;x=y;y=t;}
   if(n=="gcd")return num((double)x);return num(x?(double)(a/x*b):0);}
 if(n=="range"){double a=0,b=number(arg(0)),step=1;
   if(c.args.size()>1){a=b;b=number(arg(1));}if(c.args.size()>2)step=number(arg(2));
   if(step==0)throw std::runtime_error("range step cannot be 0");
   auto arr=std::make_shared<RuntimeArray>();
   for(double v=a;(step>0?v<b:v>b);v+=step){arr->push_back(num(v));if(arr->size()>10000000)throw std::runtime_error("range too large");}
   return RuntimeValue{arr};}
 if(n=="push"||n=="append"){auto v=arg(0);
   auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data);
   if(!a)throw std::runtime_error("push: expected array");
   (*a)->push_back(arg(1));return v;}
 if(n=="pop"){auto v=arg(0);auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data);
   if(!a||(*a)->empty())throw std::runtime_error("pop: empty array");
   auto last=(*a)->back();(*a)->pop_back();return last;}
 if(n=="average"||n=="mean"){auto v=arg(0);auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data);
   if(!a||(*a)->empty())throw std::runtime_error("average: expected non-empty array");
   double s=0;for(auto&e:**a)s+=number(e);return num(s/(double)(*a)->size());}
 if(n=="sum"){auto v=arg(0);auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data);
   if(!a)throw std::runtime_error("sum: expected array");double s=0;for(auto&e:**a)s+=number(e);return num(s);}
 if(n=="sort"){auto v=arg(0);auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data);
   if(!a)throw std::runtime_error("sort: expected array");
   std::sort((*a)->begin(),(*a)->end(),[](auto&x,auto&y){return runtime_value_to_string(x)<runtime_value_to_string(y);});
   // numeric sort when all numbers
   bool allnum=true;for(auto&e:(**a))if(!std::holds_alternative<double>(e.data))allnum=false;
   if(allnum)std::sort((*a)->begin(),(*a)->end(),[](auto&x,auto&y){return std::get<double>(x.data)<std::get<double>(y.data);});
   return v;}
 if(n=="reverse"){auto v=arg(0);auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data);
   if(!a)throw std::runtime_error("reverse: expected array");
   std::reverse((*a)->begin(),(*a)->end());return v;}
 if(n=="upper"||n=="lower"){auto s=runtime_value_to_string(arg(0));
   for(char&ch:s)ch=(char)(n=="upper"?std::toupper((unsigned char)ch):std::tolower((unsigned char)ch));return str(s);}
 if(n=="trim"){auto s=runtime_value_to_string(arg(0));
   auto b=s.find_first_not_of(" \t\r\n"),e=s.find_last_not_of(" \t\r\n");
   return str(b==std::string::npos?"":s.substr(b,e-b+1));}
 if(n=="split"){auto s=runtime_value_to_string(arg(0));auto sep=c.args.size()>1?runtime_value_to_string(arg(1)):",";
   auto arr=std::make_shared<RuntimeArray>();std::size_t pos=0;
   if(sep.empty()){for(char ch:s)arr->push_back(str(std::string(1,ch)));return RuntimeValue{arr};}
   while(true){auto f=s.find(sep,pos);arr->push_back(str(s.substr(pos,f==std::string::npos?std::string::npos:f-pos)));
     if(f==std::string::npos)break;pos=f+sep.size();}
   return RuntimeValue{arr};}
 if(n=="join"){auto v=arg(0);auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data);
   if(!a)throw std::runtime_error("join: expected array");
   auto sep=c.args.size()>1?runtime_value_to_string(arg(1)):"";std::string o;
   for(std::size_t i=0;i<(*a)->size();++i){if(i)o+=sep;o+=runtime_value_to_string((**a)[i]);}return str(o);}
 if(n=="contains"){auto v=arg(0);
   if(auto s=std::get_if<std::string>(&v.data))return boolean(s->find(runtime_value_to_string(arg(1)))!=std::string::npos);
   if(auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data)){
     auto needle=runtime_value_to_string(arg(1));
     for(auto&e:**a)if(runtime_value_to_string(e)==needle)return boolean(true);return boolean(false);}
   throw std::runtime_error("contains: expected string or array");}
 if(n=="input"){if(!c.args.empty())std::cout<<runtime_value_to_string(arg(0))<<std::flush;
   std::string line;if(!std::getline(std::cin,line))return nullv();return str(line);}
 if(n=="assert"){if(!truthy(arg(0)))throw std::runtime_error("assertion failed"+
   (c.args.size()>1?": "+runtime_value_to_string(arg(1)):""));return nullv();}
 if(n=="panic"||n=="error")throw std::runtime_error(c.args.empty()?"panic":runtime_value_to_string(arg(0)));
 if(n=="regex.is_match"||n=="regex.match"){
   try{return boolean(std::regex_search(runtime_value_to_string(arg(1)),std::regex(runtime_value_to_string(arg(0)))));}
   catch(const std::regex_error&e){throw std::runtime_error(std::string("bad regex: ")+e.what());}}
 if(n=="regex.replace"){
   auto pat=runtime_value_to_string(arg(0));
   // translate POSIX [[:space:]] class used in examples
   const std::string from="[[:space:]]";std::size_t pos;
   while((pos=pat.find(from))!=std::string::npos)pat.replace(pos,from.size(),"\\s");
   try{return str(std::regex_replace(runtime_value_to_string(arg(1)),std::regex(pat),runtime_value_to_string(arg(2))));}
   catch(const std::regex_error&e){throw std::runtime_error(std::string("bad regex: ")+e.what());}}
 if(n=="__where"){
   auto v=eval(*c.args[0]);
   auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&v.data);
   if(!a)throw std::runtime_error("where: expected dataset/array");
   auto out=std::make_shared<RuntimeArray>();
   scopes_.push_back({});
   for(auto&e:**a){scopes_.back()["item"]=Slot{e,false};
     if(truthy(eval(*c.args[1])))out->push_back(e);}
   scopes_.pop_back();return RuntimeValue{out};}
 if(n.rfind("__method_",0)==0){
   std::string m=n.substr(9);auto obj=arg(0);
   Call sub;sub.callee=m; // reuse builtins with obj first
   // build a fake call by evaluating remaining args through a wrapper: use direct dispatch
   if(m=="push"||m=="append"){auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&obj.data);
     if(!a)throw std::runtime_error(m+": expected array");(*a)->push_back(arg(1));return obj;}
   if(m=="length"||m=="len"||m=="count"||m=="size"){
     if(auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&obj.data))return num((double)(*a)->size());
     if(auto s=std::get_if<std::string>(&obj.data))return num((double)s->size());}
   throw std::runtime_error("unknown method: "+m);}
 auto f=find_function(n);
 if(!f){auto dot=n.rfind('.');if(dot!=std::string::npos)f=find_function(n.substr(dot+1));}
 if(!f){
   // struct/schema constructor call: Point(1,2)
   for(auto const&td:program_.types)if(td.name==n){
     auto r=std::make_shared<RuntimeRecord>();r->type=n;
     for(std::size_t i=0;i<td.fields.size();++i){
       if(i<c.args.size())r->fields[td.fields[i].name]=arg(i);
       else if(td.fields[i].default_value)r->fields[td.fields[i].name]=eval(*td.fields[i].default_value);
       else if(td.fields[i].required)throw std::runtime_error("missing required field '"+td.fields[i].name+"' for "+n);}
     return RuntimeValue{r};}
   throw std::runtime_error("unknown function: "+n);}
 if(f->params.size()!=c.args.size())
   throw std::runtime_error("wrong argument count for "+n+": expected "+std::to_string(f->params.size())+", got "+std::to_string(c.args.size()));
 std::vector<RuntimeValue> vals;for(auto const&a:c.args)vals.push_back(eval(*a));
 if(++depth_>1000)throw std::runtime_error("call stack too deep (recursion limit)");
 scopes_.push_back({});
 for(std::size_t i=0;i<f->params.size();++i)scopes_.back()[f->params[i].name]=Slot{vals[i],false};
 RuntimeValue result=nullv();exec_block(f->body,result);
 scopes_.pop_back();--depth_;return result;}
int Interpreter::exec_block(const std::vector<StmtPtr>&body,RuntimeValue&result){
 scopes_.push_back({});
 int flow=0;
 for(auto const&s:body){flow=exec(*s,result);if(flow)break;}
 scopes_.pop_back();return flow;}
int Interpreter::exec(const Stmt&s,RuntimeValue&result){
 if(++steps_>200000000LL)throw std::runtime_error("step limit exceeded (possible infinite loop)");
 return std::visit([&](auto const&x)->int{
  using T=std::decay_t<decltype(x)>;
  if constexpr(std::is_same_v<T,Binding>){
    scopes_.back()[x.name]=Slot{eval(*x.value),x.constant};return 0;}
  else if constexpr(std::is_same_v<T,Assign>){
    auto v=eval(*x.value);
    if(x.index){
      auto slot=lookup(x.name);if(!slot)throw std::runtime_error("assignment to undefined name: "+x.name);
      if(slot->constant)throw std::runtime_error("cannot assign to const "+x.name);
      auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&slot->value.data);
      if(!a)throw std::runtime_error(x.name+" is not an array");
      long long i=(long long)number(eval(*x.index));if(i<0)i+=(long long)(*a)->size();
      if(i<0||i>=(long long)(*a)->size())throw std::runtime_error("array index out of range");
      (**a)[(std::size_t)i]=v;return 0;}
    if(!x.member.empty()){
      auto slot=lookup(x.name);if(!slot)throw std::runtime_error("assignment to undefined name: "+x.name);
      auto r=std::get_if<std::shared_ptr<RuntimeRecord>>(&slot->value.data);
      if(!r)throw std::runtime_error(x.name+" is not a record");
      (*r)->fields[x.member]=v;return 0;}
    auto slot=lookup(x.name);
    if(!slot)throw std::runtime_error("assignment to undefined name: "+x.name+" (declare it with let first)");
    if(slot->constant)throw std::runtime_error("cannot assign to const "+x.name);
    if(x.op=="=")slot->value=v;
    else{Binary b;b.op=x.op.substr(0,1);
      // evaluate manually
      RuntimeValue cur=slot->value;
      if(b.op=="+"){auto ls=std::get_if<std::string>(&cur.data),rs=std::get_if<std::string>(&v.data);
        slot->value=(ls||rs)?str(runtime_value_to_string(cur)+runtime_value_to_string(v)):num(number(cur)+number(v));}
      else if(b.op=="-")slot->value=num(number(cur)-number(v));
      else if(b.op=="*")slot->value=num(number(cur)*number(v));
      else if(b.op=="/"){if(number(v)==0)throw std::runtime_error("division by zero");slot->value=num(number(cur)/number(v));}}
    return 0;}
  else if constexpr(std::is_same_v<T,ExprStmt>){eval(*x.value);return 0;}
  else if constexpr(std::is_same_v<T,Return>){result=eval(*x.value);return 1;}
  else if constexpr(std::is_same_v<T,Break>){return 2;}
  else if constexpr(std::is_same_v<T,Continue>){return 3;}
  else if constexpr(std::is_same_v<T,If>){
    auto&b=truthy(eval(*x.condition))?x.then_branch:x.else_branch;
    return exec_block(b,result);}
  else if constexpr(std::is_same_v<T,While>){
    while(truthy(eval(*x.condition))){
      int flow=exec_block(x.body,result);
      if(flow==1)return 1;if(flow==2)break;}
    return 0;}
  else { // For
    auto it=eval(*x.iterable);
    std::vector<RuntimeValue> items;
    if(auto a=std::get_if<std::shared_ptr<RuntimeArray>>(&it.data))items=**a;
    else if(auto s=std::get_if<std::string>(&it.data))for(char ch:*s)items.push_back(str(std::string(1,ch)));
    else if(std::holds_alternative<double>(it.data))for(double v=0;v<number(it);++v)items.push_back(num(v));
    else throw std::runtime_error("for: value is not iterable");
    for(auto&item:items){
      scopes_.push_back({{x.var,Slot{item,false}}});
      int flow=0;for(auto const&st:x.body){flow=exec(*st,result);if(flow)break;}
      scopes_.pop_back();
      if(flow==1)return 1;if(flow==2)break;}
    return 0;}
 },s.node);}
RuntimeValue Interpreter::run(){
 // load data declarations as arrays of records (validated against schema)
 for(auto const&dd:program_.data){
   auto arr=std::make_shared<RuntimeArray>();
   for(auto const&row:dd.rows){
     auto r=std::make_shared<RuntimeRecord>();r->type=dd.type;
     for(auto const&f:row)r->fields[f.first]=eval(*f.second);
     for(auto const&td:program_.types)if(td.name==dd.type)
       for(auto const&fd:td.fields){
         if(!r->fields.count(fd.name)){
           if(fd.default_value)r->fields[fd.name]=eval(*fd.default_value);
           else if(fd.required)throw std::runtime_error("data "+dd.name+": missing required field '"+fd.name+"'");}}
     arr->push_back(RuntimeValue{r});}
   scopes_[0][dd.name]=Slot{RuntimeValue{arr},false};}
 RuntimeValue result=nullv();
 for(auto const&s:program_.statements){if(exec(*s,result)==1)break;}
 if(find_function("main")){Call c;c.callee="main";return eval_call(c);}
 return result;}
std::string runtime_value_to_string(const RuntimeValue&v){
 return std::visit([](auto const&x)->std::string{
  using T=std::decay_t<decltype(x)>;
  if constexpr(std::is_same_v<T,std::monostate>)return "null";
  else if constexpr(std::is_same_v<T,bool>)return x?"true":"false";
  else if constexpr(std::is_same_v<T,std::string>)return x;
  else if constexpr(std::is_same_v<T,double>){
    if(x==std::floor(x)&&std::fabs(x)<1e15)return std::to_string((long long)x);
    std::ostringstream s;s<<x;return s.str();}
  else if constexpr(std::is_same_v<T,std::shared_ptr<RuntimeArray>>){
    std::string o="[";for(std::size_t i=0;i<x->size();++i){if(i)o+=", ";o+=runtime_value_to_string((*x)[i]);}return o+"]";}
  else {std::string o=x->type+" { ";bool first=true;
    for(auto const&f:x->fields){if(!first)o+=", ";first=false;o+=f.first+": "+runtime_value_to_string(f.second);}
    return o+" }";}
 },v.data);}
}
