#pragma once
#include <memory>
#include <string>
#include <utility>
#include <variant>
#include <vector>
namespace nudl {
struct Expr; using ExprPtr = std::unique_ptr<Expr>;
struct Literal { std::string value; enum class Kind { Number, String, Boolean, Null } kind; };
struct Name { std::string value; };
struct Unary { std::string op; ExprPtr rhs; };
struct Binary { std::string op; ExprPtr lhs, rhs; };
struct Call { std::string callee; std::vector<ExprPtr> args; };
struct Array { std::vector<ExprPtr> elements; };
struct Index { ExprPtr object; ExprPtr index; };
struct Member { ExprPtr object; std::string name; };
struct Record { std::string type; std::vector<std::pair<std::string,ExprPtr>> fields; };
struct Expr { std::variant<Literal,Name,Unary,Binary,Call,Array,Index,Member,Record> node; template<class T> Expr(T v):node(std::move(v)){} };
struct Stmt; using StmtPtr = std::unique_ptr<Stmt>;
struct Binding { bool constant=false; std::string name,type; ExprPtr value; };
struct Assign { std::string name; ExprPtr value; std::string op="="; ExprPtr index; std::string member; };
struct Return { ExprPtr value; };
struct ExprStmt { ExprPtr value; };
struct If { ExprPtr condition; std::vector<StmtPtr> then_branch, else_branch; };
struct While { ExprPtr condition; std::vector<StmtPtr> body; };
struct For { std::string var; ExprPtr iterable; std::vector<StmtPtr> body; };
struct Break {}; struct Continue {};
struct Stmt { std::variant<Binding,Assign,Return,ExprStmt,If,While,For,Break,Continue> node; template<class T> Stmt(T v):node(std::move(v)){} };
struct Parameter { std::string name,type; };
struct Function { std::string name; std::vector<Parameter> params; std::string return_type; std::vector<StmtPtr> body; };
struct FieldDecl { std::string name,type; bool required=false; ExprPtr default_value; };
struct TypeDecl { std::string name; bool is_schema=false; std::vector<FieldDecl> fields; };
struct DataDecl { std::string name,type; std::vector<std::vector<std::pair<std::string,ExprPtr>>> rows; };
struct Program { std::vector<Function> functions; std::vector<StmtPtr> statements; std::vector<TypeDecl> types; std::vector<DataDecl> data; };
}
