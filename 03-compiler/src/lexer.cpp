#include "nudl/lexer.hpp"
#include <cctype>
#include <unordered_set>
namespace nudl {
const char* token_kind_name(TokenKind k){
 switch(k){
  case TokenKind::Identifier:return "identifier"; case TokenKind::Number:return "number";
  case TokenKind::String:return "string"; case TokenKind::Keyword:return "keyword";
  case TokenKind::LParen:return "("; case TokenKind::RParen:return ")";
  case TokenKind::LBrace:return "{"; case TokenKind::RBrace:return "}";
  case TokenKind::LBracket:return "["; case TokenKind::RBracket:return "]";
  case TokenKind::Comma:return ","; case TokenKind::Colon:return ":";
  case TokenKind::Semicolon:return ";"; case TokenKind::Dot:return ".";
  case TokenKind::Arrow:return "->"; case TokenKind::Plus:return "+";
  case TokenKind::Minus:return "-"; case TokenKind::Star:return "*";
  case TokenKind::Slash:return "/"; case TokenKind::Percent:return "%";
  case TokenKind::Equal:return "="; case TokenKind::EqualEqual:return "==";
  case TokenKind::BangEqual:return "!="; case TokenKind::Less:return "<";
  case TokenKind::LessEqual:return "<="; case TokenKind::Greater:return ">";
  case TokenKind::GreaterEqual:return ">="; case TokenKind::Bang:return "!";
  case TokenKind::AndAnd:return "&&"; case TokenKind::OrOr:return "||";
  case TokenKind::End:return "end"; default:return "unknown"; } }
std::vector<Token> lex(std::string_view s){
 std::vector<Token> out; std::size_t i=0,line=1,col=1;
 auto add=[&](TokenKind k,std::string x,std::size_t l,std::size_t c){out.push_back({k,std::move(x),l,c});};
 const std::unordered_set<std::string> kw={"fn","let","const","return","if","else","while","for","in","break","continue","true","false","null","struct","schema","data","module","target","import","required","where","parallel"};
 auto adv=[&](std::size_t n=1){for(std::size_t j=0;j<n&&i<s.size();++j){if(s[i]=='\n'){++line;col=1;}else ++col;++i;}};
 while(i<s.size()){
  char c=s[i];
  if(c==' '||c=='\t'||c=='\r'||c=='\n'){adv();continue;}
  if(c=='#'||(c=='/'&&i+1<s.size()&&s[i+1]=='/')){while(i<s.size()&&s[i]!='\n')adv();continue;}
  if(c=='/'&&i+1<s.size()&&s[i+1]=='*'){adv(2);while(i+1<s.size()&&!(s[i]=='*'&&s[i+1]=='/'))adv();if(i+1<s.size())adv(2);continue;}
  auto l=line,cc=col;
  if(std::isalpha((unsigned char)c)||c=='_'){
   std::size_t j=i+1;while(j<s.size()&&(std::isalnum((unsigned char)s[j])||s[j]=='_'))++j;
   std::string x(s.substr(i,j-i));add(kw.count(x)?TokenKind::Keyword:TokenKind::Identifier,x,l,cc);adv(j-i);continue;}
  if(std::isdigit((unsigned char)c)){
   std::size_t j=i;bool dot=false;
   while(j<s.size()&&(std::isdigit((unsigned char)s[j])||s[j]=='_'||(s[j]=='.'&&!dot&&j+1<s.size()&&std::isdigit((unsigned char)s[j+1])))){if(s[j]=='.')dot=true;++j;}
   if(j<s.size()&&(s[j]=='e'||s[j]=='E')){std::size_t k=j+1;if(k<s.size()&&(s[k]=='+'||s[k]=='-'))++k;if(k<s.size()&&std::isdigit((unsigned char)s[k])){while(k<s.size()&&std::isdigit((unsigned char)s[k]))++k;j=k;}}
   std::string x;for(char ch:s.substr(i,j-i))if(ch!='_')x+=ch;
   add(TokenKind::Number,x,l,cc);adv(j-i);continue;}
  if(c=='"'||c=='\''){
   char q=c;std::string x;adv();
   while(i<s.size()&&s[i]!=q){
    if(s[i]=='\\'&&i+1<s.size()){char e=s[i+1];
     switch(e){case 'n':x+='\n';break;case 'r':x+='\r';break;case 't':x+='\t';break;case '0':x+='\0';break;default:x+=e;break;}
     adv(2);}
    else{x+=s[i];adv();}}
   if(i<s.size())adv();add(TokenKind::String,std::move(x),l,cc);continue;}
  TokenKind k=TokenKind::Unknown;std::size_t n=1;
  auto two=[&](char a){return i+1<s.size()&&s[i+1]==a;};
  switch(c){
   case '(':k=TokenKind::LParen;break;case ')':k=TokenKind::RParen;break;
   case '{':k=TokenKind::LBrace;break;case '}':k=TokenKind::RBrace;break;
   case '[':k=TokenKind::LBracket;break;case ']':k=TokenKind::RBracket;break;
   case ',':k=TokenKind::Comma;break;case ':':k=TokenKind::Colon;break;
   case ';':k=TokenKind::Semicolon;break;case '.':k=TokenKind::Dot;break;
   case '%':k=TokenKind::Percent;break;
   case '+':k=TokenKind::Plus;if(two('=')){k=TokenKind::PlusEqual;n=2;}else if(two('+')){k=TokenKind::PlusPlus;n=2;}break;
   case '*':k=TokenKind::Star;if(two('=')){k=TokenKind::StarEqual;n=2;}break;
   case '/':k=TokenKind::Slash;if(two('=')){k=TokenKind::SlashEqual;n=2;}break;
   case '!':k=TokenKind::Bang;if(two('=')){k=TokenKind::BangEqual;n=2;}break;
   case '=':k=TokenKind::Equal;if(two('=')){k=TokenKind::EqualEqual;n=2;}break;
   case '<':k=TokenKind::Less;if(two('=')){k=TokenKind::LessEqual;n=2;}break;
   case '>':k=TokenKind::Greater;if(two('=')){k=TokenKind::GreaterEqual;n=2;}break;
   case '&':if(two('&')){k=TokenKind::AndAnd;n=2;}break;
   case '|':if(two('|')){k=TokenKind::OrOr;n=2;}break;
   case '-':k=TokenKind::Minus;if(two('>')){k=TokenKind::Arrow;n=2;}else if(two('=')){k=TokenKind::MinusEqual;n=2;}else if(two('-')){k=TokenKind::MinusMinus;n=2;}break;
  }
  add(k,std::string(s.substr(i,n)),l,cc);adv(n);
 }
 out.push_back({TokenKind::End,"",line,col});return out;
}
}
