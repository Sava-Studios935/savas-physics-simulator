#include "core/solver.h"
#include <iostream>
#include <cstdio>
static std::string jesc(const std::string& s){ std::string o; for(char c: s){ if(c=='"'||c=='\\') o+='\\'; if(c=='\n') o+="\\n"; else o+=c;} return o; }
int main(int argc,char**argv){
  std::string in; std::string method="auto"; bool dump=false;
  for(int i=1;i<argc;i++){ std::string a=argv[i]; if(a.rfind("--method=",0)==0) method=a.substr(9); else if(a=="--dump") dump=true; else { if(!in.empty()) in+="\n"; in+=a; } }
  SolveOptions o; o.method=method;
  auto r=solveProblem(in,o);
  if(dump){
    std::printf("{\"ok\":%s,\"ineq\":%s,\"hasSet\":%s,\"error\":\"%s\",\"summary\":\"%s\",\"parts\":[", r.ok?"true":"false", r.isInequality?"true":"false", r.hasSet?"true":"false", jesc(r.error).c_str(), jesc(r.answerSummary).c_str());
    for(size_t i=0;i<r.set.parts.size();i++){ auto&p=r.set.parts[i]; char a[64],b[64]; std::snprintf(a,64,"%.12g",p.lo); std::snprintf(b,64,"%.12g",p.hi); std::printf("%s[%s,%s,%d,%d]", i?",":"", std::isinf(p.lo)?"null":a, std::isinf(p.hi)?"null":b, p.loClosed, p.hiClosed); }
    std::printf("],\"sols\":[");
    for(size_t i=0;i<r.solutions.size();i++) std::printf("%s%.12g", i?",":"", r.solutions[i]);
    std::printf("]}\n");
    return 0;
  }
  std::cout<<r.plainText();
  if(!r.ok) std::cout<<"ERROR: "<<r.error<<"\n";
}
