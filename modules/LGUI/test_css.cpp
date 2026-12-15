#include "css.hpp"
#include <cassert>
#include <iostream>
using namespace lgui_css;
int main(){
    auto rules=parse("/* hello */ window {color:white;} button, input {color: black; width:50%;} .primary {color:blue;} button.primary:hover {color:red;} #submit {color:green;} #submit {color:#123456;}");
    Node n{"button","submit",{"primary"},{"hover"}};
    assert(get(cascade(rules,n),"color")=="#123456");
    assert(get(cascade(rules,n),"width")=="50%");
    n.id="";assert(get(cascade(rules,n),"color")=="red");
    n.states.clear();assert(get(cascade(rules,n),"color")=="blue");
    n.classes.clear();assert(get(cascade(rules,n),"color")=="black");
    assert(get(cascade(rules,{"label","",{},{}},{{"color","white"}}),"color")=="white");
    assert(length("50%",800,0)==400);
    assert(length("12px",800,0)==12);
    assert(length("invalid",800,7)==7);
    assert(length("nan",800,7)==7);
    assert(color("#abc",0)==0xaabbcc);
    assert(color("#123456",0)==0x123456);
    assert(color("white",0)==0xffffff);
    assert(color("#qbc",17)==17);
    assert(unquote("\"Segoe UI\"")=="Segoe UI");
    auto quoted=parse("label {font-family:\"a;b\"; color:red;}");
    assert(get(cascade(quoted,{"label","",{}, {}}),"font-family")=="\"a;b\"");
    for(auto invalid:{"button {","button { color }","button:hover:unknown {color:red;}","window button {color:red;}","/* unterminated"}){
        bool failed=false;try{parse(invalid);}catch(const std::runtime_error&){failed=true;}assert(failed);
    }
    std::cout<<"CSS tests OK\n";
}
