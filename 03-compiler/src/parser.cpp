#include "nudl/parser.hpp"
namespace nudl {
Parser::Parser(std::vector<Token> x, Diagnostics& d):t_(std::move(x)),d_(d){}
const Token& Parser::peek(std::size_t off) const { static const Token end{TokenKind::End,"",1,1}; return p_+off<t_.size()?t_[p_+off]:end; }
bool Parser::match(TokenKind k){ if(peek().kind==k){++p_;return true;} return false; }
bool Parser::match_text(const char* s){ if(peek().text==s){++p_;return true;} return false; }
const Token& Parser::expect(TokenKind k,const char* m){ if(peek().kind==k) return t_[p_++]; d_.error(peek(),std::string(m)+" (got '"+peek().text+"')"); static const Token miss{TokenKind::Unknown,"",1,1}; return miss; }
std::string Parser::expect_identifier(const char* m){
 if(peek().kind==TokenKind::Identifier) return t_[p_++].text;
 // allow some keywords as names (print etc. are identifiers already)
 d_.error(peek(),m); return "_error"; }
std::string Parser::parse_type(){
 if(peek().kind!=TokenKind::Identifier&&peek().kind!=TokenKind::Keyword){d_.error(peek(),"expected type");return "any";}
 std::string t=t_[p_++].text;
 if(match(TokenKind::Less)){int depth=1;std::string inner;while(depth&&peek().kind!=TokenKind::End){if(match(TokenKind::Less))++depth;else if(match(TokenKind::Greater))--depth;else ++p_;} }
 while(peek().kind==TokenKind::LBracket&&peek(1).kind==TokenKind::RBracket){p_+=2;t+="[]";}
 return t; }
std::unique_ptr<Program> Parser::parse(){auto r=std::make_unique<Program>();while(peek().kind!=TokenKind::End)top_level(*r);return r;}
void Parser::top_level(Program& r){
 if(peek().text=="fn"){auto f=function();if(f)r.functions.push_back(std::move(*f));}
 else if(peek().text=="struct"||peek().text=="schema"){bool s=peek().text=="schema";++p_;r.types.push_back(type_decl(s));}
 else if(peek().text=="data"){++p_;r.data.push_back(data_decl());}
 else if(peek().text=="module"){
   ++p_;
   // module name(.name)*  then either { ... } or bare (stdlib headers)
   while(peek().kind==TokenKind::Identifier||peek().kind==TokenKind::Dot)++p_;
   if(match(TokenKind::LBrace)){while(peek().kind!=TokenKind::RBrace&&peek().kind!=TokenKind::End)top_level(r);expect(TokenKind::RBrace,"expected '}' after module");}
   match(TokenKind::Semicolon);
 }
 else if(peek().text=="target"){++p_;if(peek().kind==TokenKind::Identifier)++p_;match(TokenKind::Semicolon);}
 else if(peek().text=="import"){++p_;if(peek().kind==TokenKind::String||peek().kind==TokenKind::Identifier)++p_;while(match(TokenKind::Dot)){if(peek().kind==TokenKind::Identifier)++p_;}match(TokenKind::Semicolon);}
 else if(peek().text=="type"){ // type Alias<T>  / type X = Y  (declaration only)
   ++p_;if(peek().kind==TokenKind::Identifier)++p_;
   if(match(TokenKind::Less)){int d=1;while(d&&peek().kind!=TokenKind::End){if(match(TokenKind::Less))++d;else if(match(TokenKind::Greater))--d;else ++p_;}}
   if(match(TokenKind::Equal))parse_type(); match(TokenKind::Semicolon);
 }
 else if(peek().text=="parallel"){++p_;auto b=block();for(auto&s:b)r.statements.push_back(std::move(s));}
 else { r.statements.push_back(statement()); }
}
std::unique_ptr<Function> Parser::function(){
 ++p_;auto f=std::make_unique<Function>();f->name=expect_identifier("expected function name");
 if(match(TokenKind::Less)){int d=1;while(d&&peek().kind!=TokenKind::End){if(match(TokenKind::Less))++d;else if(match(TokenKind::Greater))--d;else ++p_;}}
 expect(TokenKind::LParen,"expected '('");
 if(!match(TokenKind::RParen)){
  do{Parameter q;q.name=expect_identifier("expected parameter");if(match(TokenKind::Colon))q.type=parse_type();else q.type="any";f->params.push_back(q);}while(match(TokenKind::Comma));
  expect(TokenKind::RParen,"expected ')'");}
 if(match(TokenKind::Arrow))f->return_type=parse_type();else f->return_type="any";
 if(peek().kind==TokenKind::LBrace)f->body=block();
 else match(TokenKind::Semicolon); // declaration-only (stdlib headers)
 return f; }
TypeDecl Parser::type_decl(bool schema){
 TypeDecl td;td.is_schema=schema;td.name=expect_identifier("expected type name");
 expect(TokenKind::LBrace,"expected '{'");
 while(peek().kind!=TokenKind::RBrace&&peek().kind!=TokenKind::End){
  FieldDecl fd;fd.name=expect_identifier("expected field name");
  expect(TokenKind::Colon,"expected ':' after field");fd.type=parse_type();
  if(match_text("required"))fd.required=true;
  if(match(TokenKind::Equal))fd.default_value=expression();
  match(TokenKind::Semicolon);match(TokenKind::Comma);
  td.fields.push_back(std::move(fd));}
 expect(TokenKind::RBrace,"expected '}'");match(TokenKind::Semicolon);return td; }
DataDecl Parser::data_decl(){
 DataDecl dd;dd.name=expect_identifier("expected data name");
 expect(TokenKind::Colon,"expected ':'");dd.type=parse_type();
 expect(TokenKind::LBrace,"expected '{'");
 while(peek().kind!=TokenKind::RBrace&&peek().kind!=TokenKind::End){
  expect(TokenKind::LBrace,"expected '{' row");
  std::vector<std::pair<std::string,ExprPtr>> row;
  while(peek().kind!=TokenKind::RBrace&&peek().kind!=TokenKind::End){
   std::string fn=expect_identifier("expected field");expect(TokenKind::Colon,"expected ':'");
   row.push_back({fn,expression()});match(TokenKind::Comma);}
  expect(TokenKind::RBrace,"expected '}' row");match(TokenKind::Comma);match(TokenKind::Semicolon);
  dd.rows.push_back(std::move(row));}
 expect(TokenKind::RBrace,"expected '}'");match(TokenKind::Semicolon);return dd; }
std::vector<StmtPtr> Parser::block(){
 expect(TokenKind::LBrace,"expected '{'");std::vector<StmtPtr>b;
 while(peek().kind!=TokenKind::RBrace&&peek().kind!=TokenKind::End)b.push_back(statement());
 expect(TokenKind::RBrace,"expected '}'");return b; }
StmtPtr Parser::statement(){
 if(peek().text=="let"||peek().text=="const")return binding();
 if(peek().text=="return"){++p_;ExprPtr v;
   if(peek().kind==TokenKind::Semicolon||peek().kind==TokenKind::RBrace)v=std::make_unique<Expr>(Literal{"null",Literal::Kind::Null});
   else v=expression();
   match(TokenKind::Semicolon);return std::make_unique<Stmt>(Return{std::move(v)});}
 if(peek().text=="break"){++p_;match(TokenKind::Semicolon);return std::make_unique<Stmt>(Break{});}
 if(peek().text=="continue"){++p_;match(TokenKind::Semicolon);return std::make_unique<Stmt>(Continue{});}
 if(peek().text=="if"||peek().text=="while"||peek().text=="for")return control();
 if(peek().kind==TokenKind::LBrace){ // bare block -> if(true)
   auto b=block();If s;s.condition=std::make_unique<Expr>(Literal{"true",Literal::Kind::Boolean});s.then_branch=std::move(b);return std::make_unique<Stmt>(std::move(s));}
 // assignment / compound / index-assign / member-assign / ++ --
 if(peek().kind==TokenKind::Identifier){
   auto k1=peek(1).kind;
   if(k1==TokenKind::Equal||k1==TokenKind::PlusEqual||k1==TokenKind::MinusEqual||k1==TokenKind::StarEqual||k1==TokenKind::SlashEqual){
     std::string name=t_[p_++].text;std::string op=t_[p_++].text;auto v=expression();match(TokenKind::Semicolon);
     Assign a;a.name=name;a.op=op;a.value=std::move(v);return std::make_unique<Stmt>(std::move(a));}
   if(k1==TokenKind::PlusPlus||k1==TokenKind::MinusMinus){
     std::string name=t_[p_++].text;std::string op=t_[p_++].text;match(TokenKind::Semicolon);
     Assign a;a.name=name;a.op=(op=="++"?"+=":"-=");a.value=std::make_unique<Expr>(Literal{"1",Literal::Kind::Number});return std::make_unique<Stmt>(std::move(a));}
   if(k1==TokenKind::LBracket){
     // scan to matching ] then check =
     std::size_t q=p_+1;int d=0;while(q<t_.size()){if(t_[q].kind==TokenKind::LBracket)++d;else if(t_[q].kind==TokenKind::RBracket){--d;if(!d)break;}++q;}
     if(q+1<t_.size()&&t_[q+1].kind==TokenKind::Equal){
       std::string name=t_[p_++].text;++p_;auto idx=expression();expect(TokenKind::RBracket,"expected ']'");++p_;
       auto v=expression();match(TokenKind::Semicolon);
       Assign a;a.name=name;a.index=std::move(idx);a.value=std::move(v);return std::make_unique<Stmt>(std::move(a));}}
   if(k1==TokenKind::Dot&&peek(2).kind==TokenKind::Identifier&&peek(3).kind==TokenKind::Equal){
     std::string name=t_[p_++].text;++p_;std::string mem=t_[p_++].text;++p_;
     auto v=expression();match(TokenKind::Semicolon);
     Assign a;a.name=name;a.member=mem;a.value=std::move(v);return std::make_unique<Stmt>(std::move(a));}
 }
 auto v=expression();match(TokenKind::Semicolon);
 return std::make_unique<Stmt>(ExprStmt{std::move(v)}); }
StmtPtr Parser::binding(){
 bool c=peek().text=="const";++p_;Binding b;b.constant=c;b.name=expect_identifier("expected variable name");
 if(match(TokenKind::Colon))b.type=parse_type();
 if(match(TokenKind::Equal))b.value=expression();
 else b.value=std::make_unique<Expr>(Literal{"null",Literal::Kind::Null});
 match(TokenKind::Semicolon);return std::make_unique<Stmt>(std::move(b)); }
StmtPtr Parser::control(){
 std::string kw=t_[p_++].text;
 if(kw=="for"){
   bool paren=match(TokenKind::LParen);
   std::string var=expect_identifier("expected loop variable");
   if(!match_text("in"))d_.error(peek(),"expected 'in' in for loop");
   auto it=expression();if(paren)expect(TokenKind::RParen,"expected ')'");
   For f;f.var=var;f.iterable=std::move(it);f.body=block();
   return std::make_unique<Stmt>(std::move(f));}
 bool paren=match(TokenKind::LParen);
 auto cond=expression();if(paren)expect(TokenKind::RParen,"expected ')'");
 auto body=block();
 if(kw=="while"){While w;w.condition=std::move(cond);w.body=std::move(body);return std::make_unique<Stmt>(std::move(w));}
 If s;s.condition=std::move(cond);s.then_branch=std::move(body);
 if(peek().text=="else"){++p_;
   if(peek().text=="if"){s.else_branch.push_back(control());}
   else s.else_branch=block();}
 return std::make_unique<Stmt>(std::move(s)); }
int Parser::precedence(TokenKind k)const{
 switch(k){case TokenKind::OrOr:return 1;case TokenKind::AndAnd:return 2;
  case TokenKind::EqualEqual:case TokenKind::BangEqual:return 3;
  case TokenKind::Less:case TokenKind::LessEqual:case TokenKind::Greater:case TokenKind::GreaterEqual:return 4;
  case TokenKind::Plus:case TokenKind::Minus:return 5;
  case TokenKind::Star:case TokenKind::Slash:case TokenKind::Percent:return 6;
  default:return -1;}}
ExprPtr Parser::expression(int minp){
 auto lhs=unary();
 while(true){int p=precedence(peek().kind);if(p<minp)break;Token op=t_[p_++];auto rhs=expression(p+1);
  lhs=std::make_unique<Expr>(Binary{op.text,std::move(lhs),std::move(rhs)});}
 // postfix where-filter:  expr where cond   (item bound by interpreter/codegen as-is)
 if(peek().text=="where"){++p_;auto cond=expression();
   Call c;c.callee="__where";c.args.push_back(std::move(lhs));c.args.push_back(std::move(cond));
   lhs=std::make_unique<Expr>(std::move(c));}
 return lhs; }
ExprPtr Parser::unary(){
 if(match(TokenKind::Minus))return std::make_unique<Expr>(Unary{"-",unary()});
 if(match(TokenKind::Plus))return unary();
 if(match(TokenKind::Bang))return std::make_unique<Expr>(Unary{"!",unary()});
 return primary(); }
ExprPtr Parser::postfix(ExprPtr e){
 while(true){
  if(match(TokenKind::LBracket)){auto idx=expression();expect(TokenKind::RBracket,"expected ']'");
    Index ix;ix.object=std::move(e);ix.index=std::move(idx);e=std::make_unique<Expr>(std::move(ix));}
  else if(peek().kind==TokenKind::Dot&&peek(1).kind==TokenKind::Identifier){
    ++p_;std::string m=t_[p_++].text;
    if(match(TokenKind::LParen)){ // obj.method(args) / regex.is_match(...)
      // if object is a plain name, qualified call; else member-call via __method
      if(auto* nm=std::get_if<Name>(&e->node)){
        Call c;c.callee=nm->value+"."+m;
        if(!match(TokenKind::RParen)){do{c.args.push_back(expression());}while(match(TokenKind::Comma));expect(TokenKind::RParen,"expected ')'");}
        e=std::make_unique<Expr>(std::move(c));
      } else {
        Call c;c.callee="__method_"+m;c.args.push_back(std::move(e));
        if(!match(TokenKind::RParen)){do{c.args.push_back(expression());}while(match(TokenKind::Comma));expect(TokenKind::RParen,"expected ')'");}
        e=std::make_unique<Expr>(std::move(c));
      }
    } else { Member mb;mb.object=std::move(e);mb.name=m;e=std::make_unique<Expr>(std::move(mb)); }
  }
  else break;
 }
 return e; }
ExprPtr Parser::primary(){
 Token x=peek();
 if(match(TokenKind::Number))return postfix(std::make_unique<Expr>(Literal{x.text,Literal::Kind::Number}));
 if(match(TokenKind::String))return postfix(std::make_unique<Expr>(Literal{x.text,Literal::Kind::String}));
 if(x.text=="true"||x.text=="false"){++p_;return std::make_unique<Expr>(Literal{x.text,Literal::Kind::Boolean});}
 if(x.text=="null"){++p_;return std::make_unique<Expr>(Literal{x.text,Literal::Kind::Null});}
 if(match(TokenKind::LBracket)){Array a;
   if(!match(TokenKind::RBracket)){do{a.elements.push_back(expression());}while(match(TokenKind::Comma)||peek().kind==TokenKind::LBrace);expect(TokenKind::RBracket,"expected ']'");}
   return postfix(std::make_unique<Expr>(std::move(a)));}
 if(match(TokenKind::LParen)){auto e=expression();expect(TokenKind::RParen,"expected ')'");return postfix(std::move(e));}
 if(peek().kind==TokenKind::LBrace&&peek(1).kind==TokenKind::Identifier&&peek(2).kind==TokenKind::Colon){
   ++p_;Record rec;rec.type="Record";
   while(peek().kind!=TokenKind::RBrace&&peek().kind!=TokenKind::End){
     std::string fn=expect_identifier("expected field");expect(TokenKind::Colon,"expected ':'");
     rec.fields.push_back({fn,expression()});match(TokenKind::Comma);}
   expect(TokenKind::RBrace,"expected '}'");
   return postfix(std::make_unique<Expr>(std::move(rec)));}
 if(peek().kind==TokenKind::Identifier){
   std::string n=t_[p_++].text;
   if(match(TokenKind::LParen)){Call c;c.callee=n;
     if(!match(TokenKind::RParen)){do{c.args.push_back(expression());}while(match(TokenKind::Comma));expect(TokenKind::RParen,"expected ')'");}
     return postfix(std::make_unique<Expr>(std::move(c)));}
   if(peek().kind==TokenKind::LBrace&&peek(1).kind==TokenKind::Identifier&&peek(2).kind==TokenKind::Colon){
     ++p_;Record rec;rec.type=n;
     while(peek().kind!=TokenKind::RBrace&&peek().kind!=TokenKind::End){
       std::string fn=expect_identifier("expected field");expect(TokenKind::Colon,"expected ':'");
       rec.fields.push_back({fn,expression()});match(TokenKind::Comma);}
     expect(TokenKind::RBrace,"expected '}'");
     return postfix(std::make_unique<Expr>(std::move(rec)));}
   return postfix(std::make_unique<Expr>(Name{n}));}
 d_.error(x,"expected expression");if(peek().kind!=TokenKind::End)++p_;
 return std::make_unique<Expr>(Literal{"null",Literal::Kind::Null}); }
}
