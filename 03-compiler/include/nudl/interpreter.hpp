#pragma once
#include "nudl/ast.hpp"
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>
namespace nudl {
struct RuntimeValue; using RuntimeArray=std::vector<RuntimeValue>;
struct RuntimeRecord { std::string type; std::map<std::string,RuntimeValue> fields; };
struct RuntimeValue { using Data=std::variant<std::monostate,double,bool,std::string,std::shared_ptr<RuntimeArray>,std::shared_ptr<RuntimeRecord>>; Data data; };
class Interpreter {
 public: explicit Interpreter(const Program& program); RuntimeValue run();
 private:
  struct Slot { RuntimeValue value; bool constant=false; };
  const Program& program_; std::vector<std::unordered_map<std::string,Slot>> scopes_; int depth_=0; long long steps_=0;
  RuntimeValue eval(const Expr&); RuntimeValue eval_call(const Call&); RuntimeValue eval_binary(const Binary&);
  bool truthy(const RuntimeValue&) const; static double number(const RuntimeValue&);
  int exec(const Stmt&,RuntimeValue&); int exec_block(const std::vector<StmtPtr>&,RuntimeValue&);
  const Function* find_function(const std::string&) const; Slot* lookup(const std::string&);
};
std::string runtime_value_to_string(const RuntimeValue&);
}
