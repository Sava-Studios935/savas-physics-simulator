#include "core/expr.h"
#include "core/poly.h"
#include <iostream>
int main(){
  const char* tests[] = {"x+2=8","2(x+3)=18","x/4 + 2 = 5","x^2 - 5x + 6 = 0","3x^2+2x-1","-x^2+4","(x+1)/(x-2)","2^-3","|x-3|+2","sqrt(x+1)","1/2x","2sin(x)+3","x²−5x","0.5x+1,5","xy+2","max(1, 2)","e^x","pi*x","(x+1)(x-1)","2x^2/3"};
  for(auto t: tests){
    try{ auto s=parseStatement(t); std::cout<<t<<"  ->  "<<printNode(s.lhs); if(s.hasRelation) std::cout<<"  "<<relText(s.op)<<"  "<<printNode(s.rhs); std::cout<<"\n"; }
    catch(MathError&e){ std::cout<<t<<"  ERROR: "<<e.what()<<"\n"; }
  }
  const char* bad[]={"x+","(x+1","x+1)","sinx","2 3","x=","=3","x<2<3","@","sin x"};
  for(auto t: bad){ try{ parseStatement(t); std::cout<<t<<" -> no error?!\n"; } catch(MathError&e){ std::cout<<"BAD "<<t<<" : "<<e.what()<<"\n"; } }
  Quad q=Quad::sqrtOf(Rational(8)); std::cout<<q.str()<<"\n";
  Quad r=(Quad(5)+Quad::sqrtOf(Rational(13)))/Quad(2); std::cout<<r.str()<<"\n";
  Quad c=(Quad(-3)+Quad::sqrtOf(Rational(-23)))/Quad(4); std::cout<<c.str()<<"\n";
  Poly p=Poly::fromCoeffs({6,-5,1}); std::cout<<p.str()<<"\n";
  Poly rem; auto rr=extractRationalRoots(Poly::fromCoeffs({-6,11,-6,1}),rem); for(auto&x:rr) std::cout<<"root "<<x.first.plain()<<" x"<<x.second<<"\n"; std::cout<<"rem "<<rem.str()<<"\n";
  for(auto&x: realRoots(Poly::fromCoeffs({-2,0,0,1}))) std::cout<<"x^3-2 root "<<x.text()<<"\n";
}
