#include "nudl/interpreter.hpp"
#include "nudl/lexer.hpp"
#include "nudl/parser.hpp"
#include <cassert>
#include <iostream>
#include <sstream>
static std::string run_src(const std::string& src){
 nudl::Diagnostics d; nudl::Parser p(nudl::lex(src),d); auto prog=p.parse();
 assert(d.ok());
 std::ostringstream cap; auto* old=std::cout.rdbuf(cap.rdbuf());
 nudl::Interpreter vm(*prog); auto r=vm.run();
 std::cout.rdbuf(old);
 return cap.str()+"|"+nudl::runtime_value_to_string(r);
}
int main(){
 assert(run_src("print(2+3*4);")=="14\n|null");
 assert(run_src("fn fib(n:i64)->i64{if(n<2){return n;}return fib(n-1)+fib(n-2);} print(fib(15));")=="610\n|null");
 assert(run_src("let a=[3,1,2]; sort(a); print(a, len(a), sum(a));")=="[1, 2, 3] 3 6\n|null");
 assert(run_src("let s=0; for x in range(1,11){ if(x==5){continue;} s+=x; } print(s);")=="50\n|null");
 assert(run_src("struct P{x:i64; y:i64;} let p=P{x:3,y:4}; p.x=10; print(p.x+p.y);")=="14\n|null");
 assert(run_src("schema Person{id:u64 required name:text required active:bool=true} data people:Person{{id:1,name:\"Ada\"}} print(people[0].name, people[0].active);")=="Ada true\n|null");
 assert(run_src("print(true && false, true || false, !false);")=="false true true\n|null");
 assert(run_src("let x=1; x++; x+=5; print(x);")=="7\n|null");
 bool threw=false; try{run_src("print(1/0);");}catch(...){threw=true;} assert(threw);
 threw=false; try{run_src("const x=1; x=2;");}catch(...){threw=true;} assert(threw);
 threw=false; try{run_src("print(nope);");}catch(...){threw=true;} assert(threw);
 std::cout<<"language: PASS\n"; return 0;
}
