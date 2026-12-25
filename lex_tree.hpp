#ifndef LEX_TREE_H
#define LEX_TREE_H
#include <string>
#include <vector>
#include <set>
#include <map>
struct node{
    std::string value;
    short type;
    node* left;
    node* right;
};
std::set<std::string> func={//运算符
    "+",
    "-",
    "*",
    "/",
    "sin",
    "cos",
    "ln",
    "^"
};
std::set<std::string> constant={//常数
    "e",
    "pi"
};
std::map<std::string,int> priority={//运算符优先级，数字越小优先级越低
    {"+",1},
    {"-",1},
    {"*",2},
    {"/",2},
    {"^",3},
    {"sin",4},
    {"cos",4},
    {"ln",4}
};
std::vector<std::string> lexer(std::string str){
    std::string token;
    std::vector<std::string> result;
    for(int i=0;i<str.size();i++){
        if(str[i]==' '){
            continue;
        }
        if(func.count(token)||constant.count(token)||token=="("||token==")"){//将括号与运算符还有常数直接分割为token
            result.push_back(token);
            token.clear();
        }
        if(token.empty()){
            token+=str[i];
        }
        else{//判断是否为连续字母或者连续数字
            bool cur_digit=(str[i]>='0'&&str[i]<='9');
            bool last_digit=(token.back()>='0'&&token.back()<='9');
            bool cur_alpha=(str[i]>='a'&&str[i]<='z')||(str[i]>='A'&&str[i]<='Z');
            bool last_alpha=(token.back()>='a'&&token.back()<='z')||(token.back()>='A'&&token.back()<='Z');
            if((cur_digit&&last_digit)||(cur_alpha&&last_alpha)){
                token+=str[i];
            }
            else{
                result.push_back(token);
                token.clear();
                token+=str[i];
            }
        }
    }
    if(!token.empty()){//最后一个token可能未加入
        result.push_back(token);
    }
    return result;
}
class lex_tree{
    node* root;
    private:
    node* build(std::vector<std::string> v){//递归构建语法树
        if(v.empty()){
            return nullptr;
        }
        int cnt=0,pos=-1;
        for(int i=0;i<v.size();i++){
            if(v[i]=="("){//不找括号内部
                cnt++;
            }
            else if(v[i]==")"){//不找括号内部
                cnt--;
            }
            else if(cnt==0&&priority.count(v[i])){//找优先级最低的运算符，同级取最后一个（^右结合，取第一个）
                if(pos==-1||priority[v[i]]<priority[v[pos]]||(priority[v[i]]==priority[v[pos]]&&v[i]!="^")){
                    pos=i;
                }
            }
        }
        if(pos!=-1){//递归
            node* cur=new node();
            cur->value=v[pos];
            cur->type=1;
            std::vector<std::string> left_v(v.begin(),v.begin()+pos);
            std::vector<std::string> right_v(v.begin()+pos+1,v.end());
            cur->left=build(left_v);
            cur->right=build(right_v);
            if(left_v.empty()&&v[pos]=="-"){
                cur->left=new node{"0",0,nullptr,nullptr};
            }
            return cur;
        }
        if(v.front()=="("&&v.back()==")"){//去除包裹表达式的括号
            std::vector<std::string> inner(v.begin()+1,v.end()-1);
            return build(inner);
        }
        node* cur=new node();//叶子节点
        cur->value=v[0];
        cur->type=0;
        cur->left=nullptr;
        cur->right=nullptr;
        return cur;
    }
    void destroy(node* cur){//递归释放语法树
        if(cur==nullptr){
            return;
        }
        destroy(cur->left);
        destroy(cur->right);
        delete cur;
    }
    public:
    lex_tree(std::vector<std::string> v){//由build按优先级构建语法树
        root=build(v);
    }
    ~lex_tree(){//释放内存
        destroy(root);
        root=nullptr;
    }
};
#endif
