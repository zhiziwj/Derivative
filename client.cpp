#include <iostream>
#include "lex_tree.hpp"
int main(){
    while(true){
        std::cout<<"input:";
        std::string str;
        std::cin>>str;
        if(str=="exit"){
            break;
        }
        lex_tree t(lexer(str));
        std::cout<<t.diff().to_string()<<std::endl;
    }
    return 0;
}
