#ifndef LEX_TREE_H
#define LEX_TREE_H
#include <string>
#include <vector>
#include <set>
#include <map>
#include <cctype>
struct node{
    std::string value;
    short type;//0数字或常数，1一元函数，2二元运算符，3变量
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
std::set<std::string> unary_func={//一元函数
    "sin",
    "cos",
    "ln"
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
    node* copy(node* x){//深拷贝一棵子树
        if(x==nullptr){
            return nullptr;
        }
        node* cur=new node();
        cur->value=x->value;
        cur->type=x->type;
        cur->left=copy(x->left);
        cur->right=copy(x->right);
        return cur;
    }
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
            if(unary_func.count(v[pos])){
                cur->type=1;
            }
            else{
                cur->type=2;
            }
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
        if(std::isalpha(static_cast<unsigned char>(cur->value[0]))&&!constant.count(cur->value)){
            cur->type=3;
        }
        else{
            cur->type=0;
        }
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
    node* diff_node(const node* cur){
        switch(cur->type){
            case 0:
            return new node{"0",0,nullptr,nullptr};
            case 1:
            break;
            case 2:
            if(cur->value=="+"){
                return new node{"+",2,diff_node(cur->left),diff_node(cur->right)};
            }
            if(cur->value=="-"){
                node* left;
                if(cur->left==nullptr){
                    left=new node{"0",0,nullptr,nullptr};
                }
                else{
                    left=cur->left;
                }
                return new node{"-",2,diff_node(left),diff_node(cur->right)};
            }
            if(cur->value=="*"){
                node* temp_node=new node{"+",2,nullptr,nullptr};
                temp_node->left=new node{"*",2,copy(cur->left),diff_node(cur->right)};
                temp_node->right=new node{"*",2,copy(cur->right),diff_node(cur->left)};
                return temp_node;
            }
            if(cur->value=="/"){
                node* temp_node=new node{"/",2,nullptr,nullptr};
                temp_node->left=new node{"-",2,new node{"*",2,copy(cur->right),diff_node(cur->left)},new node{"*",2,copy(cur->left),diff_node(cur->right)}};
                temp_node->right=new node{"^",2,copy(cur->right),new node{"2",0,nullptr,nullptr}};
                return temp_node;
            }
            break;
            case 3:
            return new node{"1",0,nullptr,nullptr};
        }
    }
    public:
    lex_tree(std::vector<std::string> v){//由build按优先级构建语法树
        root=build(v);
    }
    lex_tree(node* r){
        root=r;
    }
    node* get_root(){
        return root;
    }
    lex_tree diff(){
        return lex_tree(diff_node(root));
    }
    ~lex_tree(){//释放内存
        destroy(root);
        root=nullptr;
    }
};
#endif
