/*
 * test.cpp - lexical and semantic tests for lex_tree.hpp
 *
 * The test has its own small reference lexer/parser.  Expected values
 * follow normal arithmetic rules:
 *   - parentheses first
 *   - function calls
 *   - exponentiation (^), right associative
 *   - * and /, left associative
 *   - + and -, left associative
 *
 * It checks:
 *   1. lexer(expr) produces exactly the reference token sequence;
 *   2. the tree produced by lex_tree can be evaluated and its value
 *      equals the value produced by the reference parser.
 *
 * lex_tree has no public getter for its root.  To keep lex_tree.hpp
 * unchanged, "class" and "private" are rewritten while the header is
 * included.  Every standard header used by lex_tree.hpp is included
 * before those macros are defined.
 */

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <map>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#define private public
#define class struct
#include "lex_tree.hpp"
#undef class
#undef private

using std::cin;
using std::cout;
using std::string;
using std::vector;

/* ------------------------------------------------------------------ */
/* Reference lexer                                                     */
/* ------------------------------------------------------------------ */

static vector<string> referenceLexer(const string& expr) {
    vector<string> tokens;
    std::size_t i = 0;

    while (i < expr.size()) {
        unsigned char c = static_cast<unsigned char>(expr[i]);

        if (std::isspace(c)) {
            ++i;
            continue;
        }

        if (std::isdigit(c)) {
            std::size_t j = i + 1;
            while (j < expr.size() &&
                   std::isdigit(static_cast<unsigned char>(expr[j]))) {
                ++j;
            }
            tokens.push_back(expr.substr(i, j - i));
            i = j;
            continue;
        }

        if (std::isalpha(c)) {
            std::size_t j = i + 1;
            while (j < expr.size() &&
                   std::isalpha(static_cast<unsigned char>(expr[j]))) {
                ++j;
            }
            string word = expr.substr(i, j - i);
            if (word != "sin" && word != "cos" && word != "ln" &&
                word != "e" && word != "pi") {
                throw std::runtime_error("unknown identifier: " + word);
            }
            tokens.push_back(word);
            i = j;
            continue;
        }

        string one(1, expr[i]);
        if (one != "+" && one != "-" && one != "*" && one != "/" &&
            one != "^" && one != "(" && one != ")") {
            throw std::runtime_error("unknown character: " + one);
        }
        tokens.push_back(one);
        ++i;
    }

    return tokens;
}

/* ------------------------------------------------------------------ */
/* Reference recursive-descent parser/evaluator                        */
/* ------------------------------------------------------------------ */

class ReferenceParser {
public:
    explicit ReferenceParser(const vector<string>& tokens) : tokens(tokens) {}

    double parse() {
        double value = parseExpression();
        if (pos != tokens.size()) {
            throw std::runtime_error("unexpected token: " + tokens[pos]);
        }
        return value;
    }

private:
    const vector<string>& tokens;
    std::size_t pos = 0;

    bool atEnd() const {
        return pos >= tokens.size();
    }

    const string& peek() const {
        if (atEnd()) {
            throw std::runtime_error("unexpected end of expression");
        }
        return tokens[pos];
    }

    bool accept(const string& token) {
        if (!atEnd() && tokens[pos] == token) {
            ++pos;
            return true;
        }
        return false;
    }

    void expect(const string& token) {
        if (!accept(token)) {
            throw std::runtime_error("expected token: " + token);
        }
    }

    double parseExpression() {
        double value = parseTerm();
        while (!atEnd() && (peek() == "+" || peek() == "-")) {
            string op = tokens[pos++];
            double rhs = parseTerm();
            value = (op == "+") ? value + rhs : value - rhs;
        }
        return value;
    }

    double parseTerm() {
        double value = parseUnary();
        while (!atEnd() && (peek() == "*" || peek() == "/")) {
            string op = tokens[pos++];
            double rhs = parseUnary();
            value = (op == "*") ? value * rhs : value / rhs;
        }
        return value;
    }

    // Unary minus binds less tightly than "^" (so -2^2 == -(2^2)),
    // but it is allowed on the right of "^" (so 2^-3 == 2^(-3)).
    double parseUnary() {
        if (accept("-")) {
            return -parseUnary();
        }
        return parsePower();
    }

    double parsePower() {
        double base = parseFactor();
        if (accept("^")) {
            // Right associative, with a unary-minus-capable exponent.
            double exponent = parseUnary();
            return std::pow(base, exponent);
        }
        return base;
    }

    double parseFactor() {
        if (accept("(")) {
            double value = parseExpression();
            expect(")");
            return value;
        }

        if (accept("sin")) {
            expect("(");
            double argument = parseExpression();
            expect(")");
            return std::sin(argument);
        }

        if (accept("cos")) {
            expect("(");
            double argument = parseExpression();
            expect(")");
            return std::cos(argument);
        }

        if (accept("ln")) {
            expect("(");
            double argument = parseExpression();
            expect(")");
            return std::log(argument);
        }

        if (accept("e")) {
            return std::exp(1.0);
        }

        if (accept("pi")) {
            return std::acos(-1.0);
        }

        if (!atEnd()) {
            const string& token = tokens[pos];
            bool number = !token.empty() &&
                          std::all_of(token.begin(), token.end(),
                                      [](unsigned char ch) {
                                          return std::isdigit(ch) != 0;
                                      });
            if (number) {
                ++pos;
                return std::stod(token);
            }
        }

        throw std::runtime_error("invalid factor");
    }
};

/* ------------------------------------------------------------------ */
/* Evaluation of the tree built by lex_tree.hpp                        */
/* ------------------------------------------------------------------ */

struct EvalResult {
    bool ok;
    double value;
    string error;
};

static EvalResult okResult(double value) {
    return {true, value, ""};
}

static EvalResult errorResult(const string& message) {
    return {false, 0.0, message};
}

static EvalResult evaluateNode(const node* cur) {
    if (cur == nullptr) {
        return errorResult("null node");
    }

    if (cur->type == 0) {
        if (cur->left != nullptr || cur->right != nullptr) {
            return errorResult("operand node has unexpected children");
        }

        // The current lex_tree.hpp keeps e and pi as ordinary leaf nodes.
        if (cur->value == "e") {
            return okResult(std::exp(1.0));
        }
        if (cur->value == "pi") {
            return okResult(std::acos(-1.0));
        }

        std::size_t used = 0;
        double value = 0.0;
        try {
            value = std::stod(cur->value, &used);
        } catch (const std::exception&) {
            return errorResult("operand '" + cur->value + "' is not a number");
        }

        if (used != cur->value.size()) {
            return errorResult("invalid numeric operand: " + cur->value);
        }
        return okResult(value);
    }

    if (cur->type != 1 && cur->type != 2) {
        return errorResult("unknown node type");
    }

    const string& value = cur->value;

    if (value == "+" || value == "-" || value == "*" || value == "/" ||
        value == "^") {
        if (cur->type != 2) {
            return errorResult("binary operator has wrong node type");
        }
        if (cur->left == nullptr || cur->right == nullptr) {
            return errorResult("binary operator '" + value + "' has a missing child");
        }

        EvalResult lhs = evaluateNode(cur->left);
        if (!lhs.ok) {
            return lhs;
        }
        EvalResult rhs = evaluateNode(cur->right);
        if (!rhs.ok) {
            return rhs;
        }

        if (value == "+") return okResult(lhs.value + rhs.value);
        if (value == "-") return okResult(lhs.value - rhs.value);
        if (value == "*") return okResult(lhs.value * rhs.value);
        if (value == "/") return okResult(lhs.value / rhs.value);
        return okResult(std::pow(lhs.value, rhs.value));
    }

    if (value == "sin" || value == "cos" || value == "ln") {
        // lex_tree stores a unary call's argument in the right child.
        if (cur->type != 1) {
            return errorResult("unary function has wrong node type");
        }
        if (cur->left != nullptr) {
            return errorResult("function '" + value + "' has an unexpected left child");
        }
        if (cur->right == nullptr) {
            return errorResult("function '" + value + "' has no argument");
        }

        EvalResult argument = evaluateNode(cur->right);
        if (!argument.ok) {
            return argument;
        }
        if (value == "sin") return okResult(std::sin(argument.value));
        if (value == "cos") return okResult(std::cos(argument.value));
        return okResult(std::log(argument.value));
    }

    if (value == "e" || value == "pi") {
        // A constant should be a leaf.  If it has children, lex_tree has
        // treated the constant as an operator instead of as an operand.
        if (cur->left != nullptr || cur->right != nullptr) {
            return errorResult("constant '" + value + "' has unexpected children");
        }
        return okResult(value == "e" ? std::exp(1.0) : std::acos(-1.0));
    }

    return errorResult("unknown operator/function: " + value);
}

static bool closeEnough(double a, double b) {
    if (std::isnan(a) || std::isnan(b)) {
        return false;
    }
    if (!std::isfinite(a) || !std::isfinite(b)) {
        return a == b;
    }
    double scale = std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
    return std::fabs(a - b) <= 1e-9 * scale;
}

static string joinTokens(const vector<string>& tokens) {
    string result;
    for (std::size_t i = 0; i < tokens.size(); ++i) {
        if (i != 0) {
            result += " ";
        }
        result += tokens[i];
    }
    return result;
}

/* ------------------------------------------------------------------ */
/* Test expressions                                                    */
/* ------------------------------------------------------------------ */

static vector<string> makeTestCases() {
    return {
        // --- Group 1: basic arithmetic (20 cases) ---
        "1+2", "5-3", "4*6", "8/2", "12+34", "-100-25", "7*8", "144/12",
        "-1+5", "9-9", "3*0", "0/7", "123+456", "1000-1", "20*30", "81/9",
        "6+7*8", "7*8+6", "8-3+2", "8/4*2",

        // --- Group 2: precedence and associativity (20 cases) ---
        "2+3*4", "2*3+4", "2+3/4", "2/3+4", "2*3-4", "2-3*4", "8-4-2",
        "8/4/2", "2*3^2", "2^3*2", "2^3^2", "2-3+4", "2/3/4", "2+3*4-5",
        "100/10/5", "100-50-25", "2*3+4*5", "2+3*4+5", "2*3+4+5", "100/5*2",

        // --- Group 3: parentheses (20 cases) ---
        "(1+2)*3", "1+(2*3)", "(1+2)*(3+4)", "(8-3)*(2+1)", "8-(3+2)",
        "8/(4/2)", "(8/4)/2", "2*(3+4*5)", "(2+3+4)*2", "(2+3)*(4+5)",
        "1-(2-(3-4))", "(1+2)*(3+4)*(5+6)", "(2*3)+(4*5)",
        "(100/10)/(5/1)", "((2+3)*4)+1", "1+(2*(3+4))", "(1+2+3)*4",
        "1-(2+3*4)", "(2*3-4)*5", "8/(4*2)",

        // --- Group 4: functions and constants (30 cases) ---
        "sin(0)", "cos(0)", "sin(pi)", "cos(pi)", "sin(1+2)", "cos(1+2)",
        "sin(cos(0))", "cos(sin(0))", "2*sin(0)+3", "2+3*sin(0)",
        "e", "pi", "e+1", "1+e", "pi*2", "2*pi", "sin(e)", "cos(pi/2)",
        "sin(1)*2", "sin(1)+2", "2+sin(1)", "sin(1)-2", "2-sin(1)",
        "sin(0)*cos(0)", "cos(0)*sin(0)", "sin(2)/2", "2*cos(0)",
        "cos(0)+sin(0)", "sin(1/2)", "sin((1+2))",

        // --- Group 5: whitespace and multi-character tokens (10 cases) ---
        "  3 + 4 * 5  ", "sin ( 0 )", "1+ 2", "12 + 3", "1- 2", "100 / 4",
        "2 * pi", "cos ( pi )", "( 2 + 3 ) * 4", "sin(0)+cos(0)",

        // --- Group 6: unary minus (30 cases) ---
        // A negative operand after a binary operator must be parenthesized:
        // 5*(-1), 2^(-3), not 5*-1, 2^-3.
        "-1", "-2", "-(-1)", "-(-2)", "-2^2", "-(1+2)", "-1*5",
        "-1/5", "-1+5*2", "-2*3", "5+(-1)", "5-(-1)", "5*(-1)",
        "5/(-1)", "1-(-2)", "1+(-2)", "2^(-2)", "2*(-3)", "2*(-3)+4",
        "(-2)*3", "(-2)+5", "sin(-1)", "-sin(1)", "cos(-pi)",
        "-(1+2)*3", "-1^2", "(-2)^2", "2^(-3^2)", "- 1 + 5",
        "-(-1)*2",

        // --- Group 7: natural logarithm (30 cases) ---
        "ln(1)", "ln(2)", "ln(e)", "ln(pi)", "ln(1+1)", "ln(2*3)",
        "ln(e^2)", "ln(2^3)", "ln(1/2)", "ln(8/2)", "2*ln(2)", "ln(2)*2",
        "ln(2)+1", "1+ln(2)", "ln(2)-1", "1-ln(2)", "ln(2)/2", "2/ln(2)",
        "sin(ln(1))", "cos(ln(1))", "ln(sin(1))", "ln(cos(0))",
        "ln(e)+ln(e)", "ln(2)*ln(3)", "ln((1+2))", "ln ( 2 )",
        "ln(2)^2", "2^ln(2)", "-ln(e)", "ln(-1+2)"
    };
}

/*
 * A long flat expression:
 *
 *     1+1+1+ ... +1
 *
 * Every "+" has the same priority, so the current parser builds a
 * left-deep tree.  With 5000 terms this is a 9999-character expression,
 * 9999 tokens, and a tree of depth 5000.  It is used to check whether
 * lexing, building and evaluating scale to a long input.
 */
static string makeLongExpression(int terms) {
    string expr;
    expr.reserve(static_cast<std::size_t>(2 * terms - 1));
    expr += '1';
    for (int i = 1; i < terms; ++i) {
        expr += "+1";
    }
    return expr;
}

static bool runLongExpressionTest(int terms) {
    const string expr = makeLongExpression(terms);
    const vector<string> expectedTokens = referenceLexer(expr);
    const double expectedValue = ReferenceParser(expectedTokens).parse();

    auto t0 = std::chrono::steady_clock::now();
    vector<string> actualTokens = lexer(expr);
    auto t1 = std::chrono::steady_clock::now();

    lex_tree tree(actualTokens);
    auto t2 = std::chrono::steady_clock::now();

    EvalResult actualValue = evaluateNode(tree.root);
    auto t3 = std::chrono::steady_clock::now();

    auto microseconds = [](std::chrono::steady_clock::duration d) {
        return std::chrono::duration_cast<std::chrono::microseconds>(d).count();
    };

    bool tokensOk = actualTokens == expectedTokens;
    bool valueOk = actualValue.ok && closeEnough(actualValue.value, expectedValue);
    bool pass = tokensOk && valueOk;

    cout << "\n================ Long expression test ================\n";
    cout << "terms            : " << terms << "\n";
    cout << "characters       : " << expr.size() << "\n";
    cout << "token check      : " << (tokensOk ? "PASS" : "FAIL")
         << " (expected " << expectedTokens.size()
         << ", actual " << actualTokens.size() << ")\n";
    cout << "expected value   : " << std::setprecision(10) << expectedValue << "\n";
    if (actualValue.ok) {
        cout << "actual value     : " << std::setprecision(10)
             << actualValue.value << "\n";
    } else {
        cout << "actual value     : <" << actualValue.error << ">\n";
    }
    cout << "value check      : " << (valueOk ? "PASS" : "FAIL") << "\n";
    cout << "time (us)        : lexer=" << microseconds(t1 - t0)
         << ", build=" << microseconds(t2 - t1)
         << ", evaluate=" << microseconds(t3 - t2) << "\n";

    if (expr.size() > 64) {
        cout << "expression       : " << expr.substr(0, 24) << " ... "
             << expr.substr(expr.size() - 24) << "\n";
    } else {
        cout << "expression       : " << expr << "\n";
    }
    cout << "result           : " << (pass ? "PASS" : "FAIL") << "\n";

    return pass;
}

static bool is_zero_leaf(const node* cur) {
    return cur != nullptr && cur->type == 0 && cur->value == "0";
}

static bool sameTree(const node* a, const node* b) {
    if (a == nullptr || b == nullptr) {
        return a == b;
    }
    if (a->type != b->type || a->value != b->value) {
        return false;
    }
    // - with a null left child is treated as 0 - right.
    if (a->type == 2 && a->value == "-") {
        if (a->left == nullptr && (b->left == nullptr || is_zero_leaf(b->left))) {
            return sameTree(a->right, b->right);
        }
        if (b->left == nullptr && is_zero_leaf(a->left)) {
            return sameTree(a->right, b->right);
        }
    }
    // + and * are commutative; - / ^ keep their operand order.
    if (a->type == 2 && (a->value == "+" || a->value == "*")) {
        return (sameTree(a->left, b->left) && sameTree(a->right, b->right)) ||
               (sameTree(a->left, b->right) && sameTree(a->right, b->left));
    }
    return sameTree(a->left, b->left) && sameTree(a->right, b->right);
}

struct derivative_case {
    string expression;
    string expected;
};

static bool runDerivativeTests() {
    const vector<derivative_case> cases = {
        {"2", "0"},
        {"e", "0"},
        {"pi", "0"},
        {"x", "1"},
        {"y", "1"},
        {"x+2", "1+0"},
        {"2+x", "0+1"},
        {"x+x", "1+1"},
        {"x+y", "1+1"},
        {"x-2", "1-0"},
        {"2-x", "0-1"},
        {"x-x", "1-1"},
        {"x-y", "1-1"},
        {"-x", "0-1"},
        {"-(x+1)", "0-(1+0)"},
        {"x+(x-2)", "1+(1-0)"},
        {"x-(x+x)", "1-(1+1)"},
        {"(x+x)-x", "(1+1)-1"},
        {"x*2", "x*0+2*1"},
        {"2*x", "2*1+x*0"},
        {"x*x", "x*1+x*1"},
        {"x*y", "x*1+y*1"},
        {"(x+1)*2", "(x+1)*0+2*(1+0)"},
        {"x*(x+1)", "x*(1+0)+(x+1)*1"},
        {"x*2*x", "(x*2)*1+x*(x*0+2*1)"},
        {"2*(x-1)", "2*(1-0)+(x-1)*0"},
        {"x/2", "((1*2)-(x*0))/(2^2)"},
        {"2/x", "((0*x)-(2*1))/(x^2)"},
        {"x/x", "((1*x)-(x*1))/(x^2)"},
        {"x/y", "((1*y)-(x*1))/(y^2)"},
        {"(x+1)/x", "(((1+0)*x)-((x+1)*1))/(x^2)"},
        {"x/(x+1)", "((1*(x+1))-(x*(1+0)))/((x+1)^2)"},
        {"sin(x)", "cos(x)*1"},
        {"sin(2*x)", "cos(2*x)*(2*1+x*0)"},
        {"sin(x+1)", "cos(x+1)*(1+0)"},
        {"sin(x*x)", "cos(x*x)*(x*1+x*1)"},
        {"sin(sin(x))", "cos(sin(x))*(cos(x)*1)"},
        {"cos(x)", "(0-sin(x))*1"},
        {"cos(2*x)", "(0-sin(2*x))*(2*1+x*0)"},
        {"cos(x+1)", "(0-sin(x+1))*(1+0)"},
        {"cos(sin(x))", "(0-sin(sin(x)))*(cos(x)*1)"},
        {"sin(x)*cos(x)", "sin(x)*((0-sin(x))*1)+cos(x)*(cos(x)*1)"},
        {"ln(x)", "1/x"},
        {"ln(2*x)", "(2*1+x*0)/(2*x)"},
        {"ln(x+1)", "(1+0)/(x+1)"},
        {"ln(sin(x))", "(cos(x)*1)/sin(x)"},
        {"ln(x*x)", "(x*1+x*1)/(x*x)"},
        {"ln(2)", "0/2"},
        {"x^2", "(x^2)*((0*ln(x))+(2*1)/x)"},
        {"2^x", "(2^x)*((1*ln(2))+(x*0)/2)"},
        {"e^x", "(e^x)*((1*ln(e))+(x*0)/e)"},
        {"x^x", "(x^x)*((1*ln(x))+(x*1)/x)"},
        {"(x+1)^x", "((x+1)^x)*((1*ln(x+1))+(x*(1+0))/(x+1))"},
        {"2^3", "(2^3)*((0*ln(2))+(3*0)/2)"}
    };

    int passed = 0;
    cout << "\n================ Derivative tests ================\n";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        lex_tree source(lexer(cases[i].expression));
        lex_tree actual = source.diff();
        lex_tree expected(lexer(cases[i].expected));

        bool pass = sameTree(actual.root, expected.root);
        if (pass) {
            ++passed;
        }

        cout << "[" << std::setw(2) << std::setfill('0') << (i + 1)
             << std::setfill(' ') << "] " << (pass ? "PASS" : "FAIL")
             << "  " << std::left << std::setw(14) << cases[i].expression
             << std::right << " expected=" << cases[i].expected << "\n"
             << std::flush;
    }

    cout << "derivative cases: " << passed << "/" << cases.size()
         << " passed\n";
    return passed == static_cast<int>(cases.size());
}

static bool runToStringTests() {
    const vector<derivative_case> cases = {
        {"2", "2"},
        {"e", "e"},
        {"pi", "pi"},
        {"x", "x"},
        {"y", "y"},
        {"1+2", "(1+2)"},
        {"1+2*3", "(1+(2*3))"},
        {"(1+2)*3", "((1+2)*3)"},
        {"2*x+3", "((2*x)+3)"},
        {"x-(x+1)", "(x-(x+1))"},
        {"x^2", "(x^2)"},
        {"2^3^2", "(2^(3^2))"},
        {"x/(x+1)", "(x/(x+1))"},
        {"sin(x)", "sin(x)"},
        {"cos(x+1)", "cos((x+1))"},
        {"ln(x^2)", "ln((x^2))"},
        {"sin(cos(x))", "sin(cos(x))"},
        {"sin(x)+1", "(sin(x)+1)"},
        {"sin(x)^2", "(sin(x)^2)"},
        {"-x", "(0-x)"},
        {"-x^2", "(0-(x^2))"}
    };

    int passed = 0;
    cout << "\n================ To_string tests ================\n";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        lex_tree tree(lexer(cases[i].expression));
        string actual = tree.to_string();
        bool exact = actual == cases[i].expected;
        bool roundtrip = false;
        if (exact) {
            lex_tree parsed(lexer(actual));
            roundtrip = sameTree(tree.root, parsed.root);
        }
        bool pass = exact && roundtrip;
        if (pass) {
            ++passed;
        }
        cout << "[" << std::setw(2) << std::setfill('0') << (i + 1)
             << std::setfill(' ') << "] " << (pass ? "PASS" : "FAIL")
             << "  " << cases[i].expression
             << "  actual=" << actual << "\n";
    }
    cout << "to_string cases: " << passed << "/" << cases.size()
         << " passed\n";
    return passed == static_cast<int>(cases.size());
}

static bool runDerivativeToStringTests() {
    const vector<derivative_case> cases = {
        {"x+2", "(1+0)"},
        {"x*2", "((x*0)+(2*1))"},
        {"sin(x)", "(cos(x)*1)"},
        {"cos(x)", "((-sin(x))*1)"},
        {"ln(x)", "(1/x)"}
    };

    int passed = 0;
    cout << "\n================ Derivative to_string tests ================\n";
    for (std::size_t i = 0; i < cases.size(); ++i) {
        lex_tree source(lexer(cases[i].expression));
        lex_tree actual_tree = source.diff();
        string actual = actual_tree.to_string();
        bool pass = actual == cases[i].expected;
        if (pass) {
            ++passed;
        }
        cout << "[" << std::setw(2) << std::setfill('0') << (i + 1)
             << std::setfill(' ') << "] " << (pass ? "PASS" : "FAIL")
             << "  " << cases[i].expression
             << "  actual=" << actual << "\n";
    }
    cout << "derivative to_string cases: " << passed << "/" << cases.size()
         << " passed\n";
    return passed == static_cast<int>(cases.size());
}

int main(int argc, char** argv) {
    std::ios::sync_with_stdio(false);
    cin.tie(nullptr);

    int longTerms = 5000;
    if (argc > 1) {
        try {
            longTerms = std::stoi(argv[1]);
        } catch (const std::exception&) {
            cout << "invalid term count: " << argv[1] << "\n";
            return 2;
        }
        if (longTerms < 2) {
            cout << "term count must be at least 2\n";
            return 2;
        }
    }

    const vector<string> cases = makeTestCases();
    if (cases.size() != 160) {
        cout << "internal test error: expected 160 cases, got "
             << cases.size() << "\n";
        return 2;
    }

    int passed = 0;
    int lexerFailures = 0;
    int treeFailures = 0;

    cout << "lex_tree differential test: " << cases.size()
         << " cases + derivative tests + 1 long-expression test\n";
    cout << "expected semantics: standard precedence, left associativity, "
            "right-associative ^, unary minus below ^\n\n";

    for (std::size_t i = 0; i < cases.size(); ++i) {
        const string& expr = cases[i];

        vector<string> expectedTokens;
        double expectedValue = 0.0;
        bool referenceOk = true;
        string referenceError;

        try {
            expectedTokens = referenceLexer(expr);
            expectedValue = ReferenceParser(expectedTokens).parse();
        } catch (const std::exception& e) {
            referenceOk = false;
            referenceError = e.what();
        }

        vector<string> actualTokens = lexer(expr);
        EvalResult actualValue{false, 0.0, "not evaluated"};
        try {
            lex_tree tree(actualTokens);
            actualValue = evaluateNode(tree.root);
        } catch (const std::exception& e) {
            actualValue = errorResult(string("exception: ") + e.what());
        }

        bool tokensOk = referenceOk && actualTokens == expectedTokens;
        bool valueOk = referenceOk && actualValue.ok &&
                       closeEnough(actualValue.value, expectedValue);
        bool pass = tokensOk && valueOk;

        if (!tokensOk) ++lexerFailures;
        if (!valueOk) ++treeFailures;
        if (pass) ++passed;

        cout << "[" << std::setw(3) << std::setfill('0') << (i + 1)
             << std::setfill(' ') << "] " << (pass ? "PASS" : "FAIL")
             << "  " << std::left << std::setw(20) << expr << std::right;

        if (!referenceOk) {
            cout << "  reference error: " << referenceError;
        } else {
            cout << " expected=" << std::setprecision(10) << expectedValue;
            if (actualValue.ok) {
                cout << " actual=" << std::setprecision(10) << actualValue.value;
            } else {
                cout << " actual=<" << actualValue.error << ">";
            }
        }

        if (!tokensOk && referenceOk) {
            cout << "  [tokens differ]";
            cout << "\n      expected tokens: " << joinTokens(expectedTokens)
                 << "\n      actual tokens:   " << joinTokens(actualTokens);
        }
        cout << "\n";
    }

    cout << "\n================ Summary ================\n";
    cout << "cases           : " << cases.size() << "\n";
    cout << "passed          : " << passed << "\n";
    cout << "failed          : " << (cases.size() - passed) << "\n";
    cout << "lexer failures  : " << lexerFailures << "\n";
    cout << "tree failures   : " << treeFailures << "\n";

    bool derivativePass = runDerivativeTests();
    bool toStringPass = runToStringTests();
    bool derivativeToStringPass = runDerivativeToStringTests();
    bool longPass = runLongExpressionTest(longTerms);

    cout << "\n================ Overall ================\n";
    cout << "expression suite: "
         << (passed == static_cast<int>(cases.size()) ? "PASS" : "FAIL")
         << " (" << passed << "/" << cases.size() << ")\n";
    cout << "derivative tests: " << (derivativePass ? "PASS" : "FAIL") << "\n";
    cout << "to_string tests : " << (toStringPass ? "PASS" : "FAIL") << "\n";
    cout << "derivative to_string: "
         << (derivativeToStringPass ? "PASS" : "FAIL") << "\n";
    cout << "long expression: " << (longPass ? "PASS" : "FAIL")
         << " (" << longTerms << " terms)\n";

    return (passed == static_cast<int>(cases.size()) &&
            derivativePass && toStringPass && derivativeToStringPass &&
            longPass) ? 0 : 1;
}
