#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>
#include <cctype>
#include <unordered_map>

#include <nlohmann/json.hpp>

using json = nlohmann::json;

std::string text;
std::size_t pos;
std::unordered_map<std::string, std::string> variables;
std::vector<std::string> lines;
std::size_t currLine = 0;

bool isDigit(char c) {
    return c >= '0' && c <= '9';
}

bool isAlphaNumeric(char c) {
    return isDigit(c) || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

std::string trim(const std::string& s) {
    std::size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    std::size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string toUpper(std::string s) {
    for (char& c : s) c = (char)std::toupper((unsigned char)c);
    return s;
}

bool startsWithWord(const std::string& s, const std::string& word) {
    std::string u = toUpper(s);
    std::string w = toUpper(word);
    if (u.rfind(w, 0) != 0) return false;
    return s.size() == w.size() || !isAlphaNumeric(s[w.size()]);
}

void spaces() {
    while (pos < text.size() &&
           (text[pos] == ' ' || text[pos] == '\n' || text[pos] == '\r' ||
            text[pos] == '\n'))
        ++pos;
}

std::string typeOf(const json& value) {
    if (!value.is_object()) return "unknown";
    if (value.contains("result-type") && value["result-type"].is_string())
        return value["result-type"].get<std::string>();
    if (value.contains("type") && value["type"] == "variable-reference") {
        if (value.contains("variable-type") && value["variable-type"].is_string()) {
            std::string t = value["variable-type"].get<std::string>();
            if (t != "unknown" && !t.empty()) return t;
        }
        if (value.contains("variable-name") && value["variable-name"].is_string()) {
            auto it = variables.find(value["variable-name"].get<std::string>());
            if (it != variables.end()) return it->second;
        }
    }
    if (value.contains("constant-type") && value["constant-type"].is_string())
        return value["constant-type"].get<std::string>();
    return "unknown";
}

bool isWordOperator(const std::string& opIn) {
    std::string op = opIn;
    for (char& c : op) c = (char)std::toupper((unsigned char)c);
    if (pos + op.size() > text.size()) return false;
    for (std::size_t i = 0; i < op.size(); ++i) {
        char c = text[pos + i];
        if (c >= 'a' && c <= 'z') c = char(c - 'a' + 'A');
        if (c != op[i]) return false;
    }
    std::size_t end = pos + op.size();
    return end == text.size() ||
           (!isAlphaNumeric(text[end]) && text[end] != '_');
}

bool consumeIncrementOperator(std::string& op) {
    spaces();
    if (pos + 1 >= text.size() || text[pos + 1] != text[pos]) return false;
    if (text[pos] != '+' && text[pos] != '-') return false;
    op = text.substr(pos, 2);
    pos += 2;
    spaces();
    return true;
}

json expression();
json logicalOrExpression();
json pointerExpression();
json unaryExpression();
json parseIfStatement();
json parseWhileStatement();
json parseForStatement();
json parseSubStatement();
json parseFunctionStatement();
json parseReturnStatement();
json statement();

json expression() {
    json condition = logicalOrExpression();
    spaces();
    
    if (pos < text.size() && text[pos] == '?') {
        ++pos;
        spaces();
        
        json ifTrue = expression();
        spaces();
        
        if (pos < text.size() && text[pos] == ':') {
            ++pos;
            spaces();
        }
        
        json ifFalse = expression();
        
        return {
            {"type", "conditional-expression"},
            {"result-type", typeOf(ifTrue)},
            {"condition", condition},
            {"if-true", ifTrue},
            {"if-false", ifFalse}
        };
    }
    return condition;
}

json makeBinaryOperation(const std::string& op, const json& left,
                         const json& right) {
    std::string nodeType;
    if (op == "+" && (typeOf(left) == "string" || typeOf(right) == "string")) {
    return {
        {"type", "string-concatenation"},
        {"result-type", "string"},
        {"left", left},
        {"right", right}
    };
}
    if (op == "+") nodeType = "sum";
    else if (op == "-") nodeType = "difference";
    else if (op == "*") nodeType = "product";
    else if (op == "/") nodeType = "quotient";
    else if (op == "\\" || op == "DIV") nodeType = "integer-quotient";
    else if (op == "MOD") nodeType = "modulo";
    else if (op == "^") nodeType = "power";
    else if (op == "=" || op == "==") nodeType = "equals";
    else if (op == "<") nodeType = "less";
    else if (op == "<=") nodeType = "less-or-equal";
    else if (op == ">") nodeType = "greater";
    else if (op == ">=") nodeType = "greater-or-equal";
    else if (op == "<>" || op == "!=") nodeType = "not-equal";
    else if (op == "&&") {
        nodeType = "logical-and";
    } else if (op == "AND") {
        nodeType = typeOf(left) == "boolean" && typeOf(right) == "boolean"
                       ? "logical-and" : "bitwise-and";
    } else if (op == "&") {
        nodeType = "bitwise-and";
    } else if (op == "||") {
        nodeType = "logical-or";
    } else if (op == "OR") {
        nodeType = typeOf(left) == "boolean" && typeOf(right) == "boolean"
                       ? "logical-or" : "bitwise-or";
    } else if (op == "|") {
        nodeType = "bitwise-or";
    } else if (op == "XOR") {
        nodeType = "bitwise-xor";
    } else if (op == "<<") {
        nodeType = "bitwise-shift-left";
    } else if (op == ">>" || op == "SHR" || op == "SAR") {
        nodeType = "arithmetic-bitwise-shift-right";
    } else if (op == ">>>" || op == "SHRLOG") {
        nodeType = "logic-bitwise-shift-right";
    } else {
        nodeType = "unknown";
    }

    std::string leftType = typeOf(left);
    std::string rightType = typeOf(right);
    const bool comparison = nodeType == "equals" || nodeType == "less" ||
                            nodeType == "less-or-equal" ||
                            nodeType == "greater" ||
                            nodeType == "greater-or-equal" ||
                            nodeType == "not-equal";
    const bool bitwise = nodeType == "bitwise-and" ||
                         nodeType == "bitwise-or" ||
                         nodeType == "bitwise-xor" ||
                         nodeType == "bitwise-shift-left" ||
                         nodeType == "arithmetic-bitwise-shift-right" ||
                         nodeType == "logic-bitwise-shift-right";
    std::string resultType = comparison || nodeType == "logical-and" ||
                                     nodeType == "logical-or"
                                 ? "boolean"
                                 : (bitwise 
                                        ? "int"
                                        : (op == "\\" || op == "DIV" ||
                                            op == "MOD"
                                                ? "integer"
                                                : (op == "/" || leftType == "real" ||
                                                    rightType == "real"
                                                    ? "real" : "integer")));

    if (nodeType == "bitwise-shift-left" ||
        nodeType == "arithmetic-bitwise-shift-right" ||
        nodeType == "logic-bitwise-shift-right") {
        json amount = right;
        if (right.is_object() && right.value("type", "") == "literal-constant")
            amount = right["constant-value"];
        return {{"type", nodeType}, {"result-type", "int"},
                {"amount", amount}, {"argument", left}};
    }

    return {{"type", nodeType}, {"result-type", resultType},
            {"left", left}, {"right", right}};
}

json primaryExpression() {
    spaces();
    if (pos >= text.size()) return json{};

    if (text[pos] == '(') {
    ++pos;
    spaces();

    std::size_t start = pos;
    while (pos < text.size() && (isAlphaNumeric(text[pos]) || text[pos] == '_')) {
        ++pos;
    }
    std::string potentialType = text.substr(start, pos - start);
    spaces();
    
    if (pos < text.size() && text[pos] == ')' && 
       (potentialType == "int" || potentialType == "integer" || potentialType == "real" || 
        potentialType == "boolean" || potentialType == "string")) {
        ++pos; 
        spaces();
        
        json operand = unaryExpression();
        
        return {
            {"type", "type-cast"},
            {"result-type", potentialType},
            {"argument", operand}
        };
    }
    pos = start; 
    
    json innerExpr = expression();
    spaces();
    if (pos < text.size() && text[pos] == ')') ++pos;
    return {
        {"type", "parentheses"},
        {"result-type", typeOf(innerExpr)},
        {"argument", innerExpr}
    };
}

    if (text[pos] == '"') {
        std::size_t start = ++pos;
        while (pos < text.size() && text[pos] != '"') ++pos;
        if (pos >= text.size()) return json();
            std::string value = text.substr(start, pos - start);
            ++pos;
            return { {"type", "literal-constant"}, {"constant-type", "string"}, 
                    {"constant-value", value} };
    }
    if (isDigit(text[pos]) || text[pos] == '.' ||
        (text[pos] == '-' && pos + 1 < text.size() &&
         (isDigit(text[pos + 1]) || text[pos + 1] == '.'))) {
        std::size_t start = pos++;
        while (pos < text.size() &&
               (isDigit(text[pos]) || text[pos] == '.'))
            ++pos;
        std::string number = text.substr(start, pos - start);
        if (number.find('.') != std::string::npos) {
            return {{"type", "literal-constant"}, {"constant-type", "real"},
                    {"constant-value", std::stod(number)}};
        }
        return {{"type", "literal-constant"}, {"constant-type", "integer"},
                {"constant-value", std::stoi(number)}};
    }

    std::size_t start = pos;
    while (pos < text.size() &&
           (isAlphaNumeric(text[pos]) || text[pos] == '_'))
        ++pos;
    std::string name = text.substr(start, pos - start);
    if (name.empty()) return json();

    std::string varType = "unknown";
    auto it = variables.find(name);
    if (it != variables.end()) varType = it->second;

    return {
        {"type", "variable-reference"},
        {"variable-name", name},
        {"variable-type", varType},
        {"variable-usage", "rvalue"}
    };
}

json postfixExpression() {
    json value = primaryExpression();
    spaces();

    while (true) {
        if (pos < text.size() && text[pos] == '(') {
            ++pos;
            json args = json::array();
            spaces();
            
            if (pos < text.size() && text[pos] != ')') {
                while (true) {
                    args.push_back(expression());
                    spaces();
                    if (pos < text.size() && text[pos] == ',') {
                        ++pos;
                        spaces();
                    } else {
                        break;
                    }
                }
            }
            if (pos < text.size() && text[pos] == ')') ++pos;
            
            std::string funcName = "unknown";
            if (value.contains("variable-name") && value["variable-name"].is_string()) {
                funcName = value["variable-name"].get<std::string>();
            }
            
            value = {
                {"type", "function-call"},
                {"function-name", funcName},
                {"result-type", "unknown"},
                {"arguments", args}
            };
        }
        else if (pos < text.size() && text[pos] == '[') {
            ++pos;
            spaces();
            json indices = json::array();
            while (pos < text.size() && text[pos] != ']') {
                indices.push_back(expression());
                spaces();
                if (pos < text.size() && text[pos] == ',') {
                    ++pos;
                    spaces();
                } else {
                    break;
                }
            }
            if (pos < text.size() && text[pos] == ']') ++pos;
            value = {
                {"type", "index"},
                {"array-expression", value},
                {"result-type", "unknown"},
                {"indices", indices}
            };
        }
        else {
            std::string op;
            if (consumeIncrementOperator(op)) {
                std::string nodeType = op == "++" ? "postfix-increment"
                                                    : "postfix-decrement";
                value = {{"type", nodeType}, {"result-type", typeOf(value)},
                        {"argument", value}};
            } else {
                break;
            }
        }
        spaces();
    }
    return value;
}

json powerExpression() {
    json left = unaryExpression();
    spaces();
    if (pos < text.size() && text[pos] == '^') {
        ++pos;
        json right = unaryExpression();
        return makeBinaryOperation("^", left, right);
    }
    return left;
}

json unaryExpression() {
    std::string op;
    if (consumeIncrementOperator(op)) {
        json argument = unaryExpression();
        std::string nodeType = op == "++" ? "prefix-increment"
                                            : "prefix-decrement";
        return {{"type", nodeType}, {"result-type", typeOf(argument)},
                {"argument", argument}};
    }
    spaces();
    if ((pos < text.size() && (text[pos] == '!' || text[pos] == '~')) ||
        isWordOperator("NOT")) {
        bool isLogicalSymbol = text[pos] == '!';
        bool isBitwiseSymbol = text[pos] == '~';
        bool isNotWord = isWordOperator("NOT");
        if (isNotWord) pos += 3;
        else ++pos;
        json argument = unaryExpression();
        std::string nodeType =
            isLogicalSymbol || (isNotWord && typeOf(argument) == "boolean")
                ? "logical-not" : "bitwise-not";
        if (isBitwiseSymbol) nodeType = "bitwise-not";
        return {{"type", nodeType},
                {"result-type", nodeType == "logical-not" ? "boolean" : "int"},
                {"argument", argument}};
    }
    spaces();
    if (pos < text.size() && (text[pos] == '-' || text[pos] == '+')) {
        char sign = text[pos++];
        spaces();
        json operand = unaryExpression();
        if (sign == '+') return operand;
        json zero = {
            {"type", "literal-constant"},
            {"constant-type", "integer"},
            {"constant-value", 0}
        };
    return makeBinaryOperation("-", zero, operand);
}
return pointerExpression();
}

json multiplicativeExpression() {
    json left = powerExpression();
    while (true) {
        spaces();
        std::string op;
        if (pos < text.size() &&
            (text[pos] == '*' || text[pos] == '/' || text[pos] == '\\')) {
            if (pos + 1 < text.size() && text[pos + 1] == '=')
                break;
            op.assign(1, text[pos++]);
        }
        else if (isWordOperator("MOD")) {
            if (pos + 3 < text.size() && text[pos + 3] == '=')
                break;
            op = "MOD";
            pos += 3;
        }
        else if (isWordOperator("DIV")) {
            if (pos + 3 < text.size() && text[pos + 3] == '=')
                break;
            op = "DIV";
            pos += 3;
        } else {
            break;
        }
        json right = unaryExpression();
        left = makeBinaryOperation(op, left, right);
    }
    return left;
}

json additiveExpression() {
    json left = multiplicativeExpression();
    while (true) {
        spaces();
        if (pos >= text.size() || (text[pos] != '+' && text[pos] != '-'))
            break;
        if (pos + 1 < text.size() && text[pos + 1] == '=')
            break;
        std::string op(1, text[pos++]);
        json right = multiplicativeExpression();
        left = makeBinaryOperation(op, left, right);
    }
    return left;
}

json shiftExpression() {
    json left = additiveExpression();
    while (true) {
        spaces();
        std::string op;
        std::size_t consumed = 0;
        if (text.compare(pos, 3, ">>>") == 0) {
            op = ">>>";
            consumed = 3;
        } else if (text.compare(pos, 2, "<<") == 0 ||
                   text.compare(pos, 2, ">>") == 0) {
            op = text.substr(pos, 2);
            consumed = 2;
        } else if (isWordOperator("SHRLOG")) {
            op = "SHRLOG";
            consumed = 6;
        } else if (isWordOperator("SHR")) {
            op = "SHR";
            consumed = 3;
        } else if (isWordOperator("SAR")) {
            op = "SAR";
            consumed = 3;
        } else if (isWordOperator("SHL")) {
            op = "<<";
            consumed = 3;
        } else {
            break;
        }
        if (pos + consumed < text.size() && text[pos + consumed] == '=')
             break;
        pos += consumed;
        json right = additiveExpression();
        left = makeBinaryOperation(op, left, right);
    }
    return left;
}

json relationalExpression() {
    json left = shiftExpression();
    while (true) {
        spaces();
        std::string op;
        if (text.compare(pos, 2, "<=") == 0 ||
            text.compare(pos, 2, ">=") == 0 ||
            text.compare(pos, 2, "<>") == 0 ||
            text.compare(pos, 2, "!=") == 0) {
            op = text.substr(pos, 2);
        } else if (pos < text.size() &&
                   (text[pos] == '<' || text[pos] == '>')) {
            op = text.substr(pos, 1);
        } else {
            break;
        }
        pos += op.size();
        json right = shiftExpression();
        left = makeBinaryOperation(op, left, right);
    }
    return left;
}

json equalityExpression() {
    json left = relationalExpression();
    while (true) {
        spaces();
        std::string op;
        if (text.compare(pos, 2, "==") == 0) op = "==";
        else if (text.compare(pos, 2, "!=") == 0 ||
                 text.compare(pos, 2, "<>") == 0) op = text.substr(pos, 2);
        else if (pos < text.size() && text[pos] == '=' &&
         !(pos > 0 && (text[pos - 1] == '+' || text[pos - 1] == '-' ||
                       text[pos - 1] == '*' || text[pos - 1] == '/' ||
                       text[pos - 1] == '&' || text[pos - 1] == '|' ||
                       text[pos - 1] == '^' ||
                       text[pos - 1] == '<' || text[pos - 1] == '>'))) op = "=";
        else break;
        pos += op.size();
        json right = relationalExpression();
        left = makeBinaryOperation(op, left, right);
    }
    return left;
}

json bitwiseAndExpression() {
    json left = equalityExpression();
    while (true) {
        spaces();
        if (pos >= text.size() || text[pos] != '&' ||
            (pos + 1 < text.size() && text[pos + 1] == '&') ||
            (pos + 1 < text.size() && text[pos + 1] == '='))
            break;
        ++pos;
        json right = equalityExpression();
        left = makeBinaryOperation("&", left, right);
    }
    return left;
}

json bitwiseXorExpression() {
    json left = bitwiseAndExpression();
    while (true) {
        spaces();
        if (!isWordOperator("XOR")) break;
        if (pos + 3 < text.size() && text[pos + 3] == '=') break;
        pos += 3;
        json right = bitwiseAndExpression();
        left = makeBinaryOperation("XOR", left, right);
    }
    return left;
}

json bitwiseOrExpression() {
    json left = bitwiseXorExpression();
    while (true) {
        spaces();
        if (pos >= text.size() || text[pos] != '|' ||
            (pos + 1 < text.size() && text[pos + 1] == '|'))
            break;
        ++pos;
        json right = bitwiseXorExpression();
        left = makeBinaryOperation("|", left, right);
    }
    return left;
}

json logicalAndExpression() {
    json left = bitwiseOrExpression();
    while (true) {
        spaces();
        std::string op;
        if (text.compare(pos, 2, "&&") == 0) {
            op = "&&";
            pos += 2;
        } else if (isWordOperator("AND")) {
            op = "AND";
            pos += 3;
        } else {
            break;
        }
        json right = bitwiseOrExpression();
        left = makeBinaryOperation(op, left, right);
    }
    return left;
}

json logicalOrExpression() {
    json left = logicalAndExpression();
    while (true) {
        spaces();
        std::string op;
        if (text.compare(pos, 2, "||") == 0) {
            op = "||";
            pos += 2;
        } else if (isWordOperator("OR")) {
            op = "OR";
            pos += 2;
        } else {
            break;
        }
        json right = logicalAndExpression();
        left = makeBinaryOperation(op, left, right);
    }
    return left;
}

std::string consumeAssignmentOperator() {
    if (pos >= text.size()) return "";

    if (pos + 1 < text.size()) {
        std::string op2 = text.substr(pos, 2);
        if (op2 == "+=" || op2 == "-=" || op2 == "*=" || op2 == "/=" || 
            op2 == "\\=" || op2 == "%=" || op2 == "^=" || op2 == "&=" || 
            op2 == "|=") {
            pos += 2;
            return op2;
        }
    }

    if (isWordOperator("MOD=")) { 
        pos += 4; 
        return "MOD="; 
    }
    if (isWordOperator("DIV=")) { 
        pos += 4; 
        return "DIV="; 
    }
    if (isWordOperator("XOR=")) { 
        pos += 4; 
        return "XOR="; 
    }
    if (isWordOperator("SHL=")) { 
        pos += 4; 
        return "SHL="; 
    }
    if (isWordOperator("SHR=")) { 
        pos += 4; 
        return "SHR="; 
    }
    if (isWordOperator("SAR=")) { 
        pos += 4; 
        return "SAR="; 
    }

    if (text[pos] == '=') {
        pos += 1;
        return "=";
    }

    return "";
}

json assignmentExpression() {
    spaces();
    std::size_t start = pos;
    while (pos < text.size() && (isAlphaNumeric(text[pos]) || text[pos] == '_')) {
        ++pos;
    }
    if (start == pos) return json();
    std::string varName = text.substr(start, pos - start);
    spaces();

    std::string op = consumeAssignmentOperator();
    if (op.empty()) return json();

    spaces();

    json rightExpr = expression();

    std::string nodeType;
    std::string assignmentType = typeOf(rightExpr);

    if (op == "=") nodeType = "assignment";
    else if (op == "+=") nodeType = "assignment-sum";
    else if (op == "-=") nodeType = "assignment-difference";
    else if (op == "*=") nodeType = "assignment-product";
    else if (op == "/=") nodeType = "assignment-quotient";
    else if (op == "\\=" || op == "DIV=") nodeType = "assignment-integer-quotient";
    else if (op == "%=" || op == "MOD=") nodeType = "assignment-modulo";
    else if (op == "^=") nodeType = "assignment-power";
    else if (op == "&=") nodeType = "assignment-bitwise-and";
    else if (op == "|=") nodeType = "assignment-bitwise-or";
    else if (op == "XOR=") nodeType = "assignment-bitwise-xor";
    else if (op == "«=" || op == "SHL=") nodeType = "assignment-bitwise-shift-left";
    else if (op == "»=" || op == "SAR=") nodeType = "assignment-arithmetic-bitwise-shift-right";
    else if (op == "»>=" || op == "SHR=") nodeType = "assignment-logic-bitwise-shift-right";
    else return json();

    variables[varName] = assignmentType;

    return {
        {"type", nodeType},
        {"assignment-type", assignmentType},
        {"variable", varName},
        {"expression", rightExpr}
    };
}

json pointerExpression() {
    spaces();
    
    if (pos < text.size() && text[pos] == '*') {
        ++pos;
        json operand = pointerExpression();
        std::string resType = typeOf(operand);
        return {{"type", "dereference"}, {"result-type", resType}, {"argument", operand}};
    }
    
    if (pos < text.size() && text[pos] == '&' && (pos + 1 >= text.size() || text[pos + 1] != '&')) {
        ++pos; 
        json operand = pointerExpression();
        std::string resType = typeOf(operand) + "*";
        return {{"type", "address"}, {"result-type", resType}, {"argument", operand}};
    }
    return postfixExpression(); 
}


std::string getCurrentLine() {
    if (currLine < lines.size()) return lines[currLine];
    return "";
}

json parseSimpleStatement(const std::string& src) {
    std::string s = trim(src);
    if (s.empty()) return json();

    static const std::vector<std::string> assignOps = {
        "»>=", "«=", "»=",
        "+=", "-=", "*=", "/=", "\\=", "^=", "&=", "|=",
        "MOD=", "DIV=", "SHL=", "SHR=", "SAR=", "SHRLOG=", "AND=", "OR=", "XOR=",
        "="
    };

    std::size_t assignPos = std::string::npos;
    std::string assignOp;
    bool inString = false;

    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '"') { inString = !inString; continue; }
        if (inString) continue;

        for (const std::string& op : assignOps) {
            if (s.compare(i, op.size(), op) != 0) continue;

            if (op == "=") {
                if (i + 1 < s.size() && s[i + 1] == '=') break;
                if (i > 0 && (s[i - 1] == '!' || s[i - 1] == '<' ||
                              s[i - 1] == '>' || s[i - 1] == '=')) break;
            }
            assignPos = i;
            assignOp = op;
            break;
        }
        if (assignPos != std::string::npos) break;
    }

    if (assignPos == std::string::npos) {
        text = s;
        pos = 0;
        json expr = expression();
        if (expr.is_null()) return json();
        return {
            {"type", "expression-statement"},
            {"expression", expr}
        };
    }

    std::string varName = trim(s.substr(0, assignPos));
    if (startsWithWord(varName, "LET")) {
        varName = trim(varName.substr(3));
    }

    text = trim(s.substr(assignPos + assignOp.size()));
    pos = 0;
    json expr = expression();
    std::string exprType = typeOf(expr);
    variables[varName] = exprType;

    std::string assignType = "assignment";
    if (assignOp == "+=") assignType = "assignment-sum";
    else if (assignOp == "-=") assignType = "assignment-difference";
    else if (assignOp == "*=") assignType = "assignment-product";
    else if (assignOp == "/=") assignType = "assignment-quotient";
    else if (assignOp == "\\=" || assignOp == "DIV=") assignType = "assignment-integer-quotient";
    else if (assignOp == "MOD=") assignType = "assignment-modulo";
    else if (assignOp == "^=") assignType = "assignment-power";
    else if (assignOp == "&=" || assignOp == "AND=") assignType = "assignment-bitwise-and";
    else if (assignOp == "|=" || assignOp == "OR=") assignType = "assignment-bitwise-or";
    else if (assignOp == "XOR=") assignType = "assignment-bitwise-xor";
    else if (assignOp == "«=" || assignOp == "SHL=") assignType = "assignment-bitwise-shift-left";
    else if (assignOp == "»=" || assignOp == "SHR=" || assignOp == "SAR=")
        assignType = "assignment-arithmetic-bitwise-shift-right";
    else if (assignOp == "»>=" || assignOp == "SHRLOG=")
        assignType = "assignment-logic-bitwise-shift-right";

    return {
        {"type", assignType},
        {"assignment-type", exprType},
        {"variable", varName},
        {"expression", expr}
    };
}

json parseIfStatement() {
    std::string line = trim(getCurrentLine());
    std::size_t thenPos = std::string::npos;
    bool inStr = false;
    for (std::size_t i = 2; i + 4 <= line.size(); ++i) {
        if (line[i] == '"') { inStr = !inStr; continue; }
        if (inStr) continue;
        if (toUpper(line.substr(i, 4)) == "THEN" &&
            (i + 4 == line.size() || !isAlphaNumeric(line[i + 4]))) {
            thenPos = i;
            break;
        }
    }
    if (thenPos == std::string::npos) return json();

    std::string conditionStr = trim(line.substr(2, thenPos - 2));
    std::string restAfterThen = trim(line.substr(thenPos + 4));

    text = conditionStr;
    pos = 0;
    json condition = expression();

    json ifTrueBlock = json::array();
    json ifFalseBlock = json::array();

    if (!restAfterThen.empty()) {
        std::string upperRest = toUpper(restAfterThen);
        std::size_t elsePos = std::string::npos;
        inStr = false;
        for (std::size_t i = 0; i + 4 <= restAfterThen.size(); ++i) {
            if (restAfterThen[i] == '"') { inStr = !inStr; continue; }
            if (inStr) continue;
            if (upperRest.compare(i, 4, "ELSE") == 0 &&
                (i + 4 == restAfterThen.size() || !isAlphaNumeric(restAfterThen[i + 4]))) {
                elsePos = i;
                break;
            }
        }

        std::string thenPart = trim(elsePos == std::string::npos
                                    ? restAfterThen : restAfterThen.substr(0, elsePos));
        if (!thenPart.empty()) {
            json thenStmt = parseSimpleStatement(thenPart);
            if (!thenStmt.is_null()) ifTrueBlock.push_back(thenStmt);
        }
        if (elsePos != std::string::npos) {
            std::string elsePart = trim(restAfterThen.substr(elsePos + 4));
            if (!elsePart.empty()) {
                json elseStmt = parseSimpleStatement(elsePart);
                if (!elseStmt.is_null()) ifFalseBlock.push_back(elseStmt);
            }
        }
        currLine++;
        return {
            {"type", "conditional-statement"},
            {"condition", condition},
            {"if-true", {{"type", "compound-statement"}, {"statements", ifTrueBlock}}},
            {"if-false", {{"type", "compound-statement"}, {"statements", ifFalseBlock}}}
        };
    }

    bool inElse = false;
    currLine++;
    while (currLine < lines.size()) {
        std::string currStr = trim(getCurrentLine());
        std::string currUpper = toUpper(currStr);

        if (currUpper == "ELSE") { inElse = true; currLine++; continue; }
        if (currUpper == "ENDIF" || currUpper == "END IF") { currLine++; break; }

        json innerStmt = statement();
        if (inElse) ifFalseBlock.push_back(innerStmt);
        else ifTrueBlock.push_back(innerStmt);
    }

    return {
        {"type", "conditional-statement"},
        {"condition", condition},
        {"if-true", {{"type", "compound-statement"}, {"statements", ifTrueBlock}}},
        {"if-false", {{"type", "compound-statement"}, {"statements", ifFalseBlock}}}
    };
}

json parseWhileStatement() {
    std::string line = trim(getCurrentLine());
    std::string rest = trim(line.substr(5));
    std::string upperRest = toUpper(rest);
    if (upperRest.size() >= 2 && upperRest.substr(upperRest.size() - 2) == "DO") {
        rest = trim(rest.substr(0, rest.size() - 2));
    }

    text = rest;
    pos = 0;
    json condition = expression();

    if (condition.is_null() || condition.empty()){
        currLine++;
        return json();
    }
    json loopBody = json::array();
    currLine++;

    while (currLine < lines.size()) {
        std::string currStr = trim(getCurrentLine());
        std::string currUpper = toUpper(currStr);

        if (currUpper == "WEND" || currUpper == "END WHILE" ||
            currUpper == "ENDWHILE" || currUpper == "LOOP") {
            currLine++;
            break;
        }

        json innerStmt = statement();
        loopBody.push_back(innerStmt);
    }

    return {
        {"type", "loop-statement"},
        {"begin-condition", condition},
        {"loop-body", {{"type", "compound-statement"}, {"statements", loopBody}}}
    };
}

json parseForStatement() {
    std::string line = trim(getCurrentLine());
    std::string rest = trim(line.substr(3));

    std::size_t eq = rest.find('=');
    if (eq == std::string::npos) { currLine++; return json(); }

    std::string idxName = trim(rest.substr(0, eq));
    std::string afterEq = trim(rest.substr(eq + 1));

    std::string upperAfter = toUpper(afterEq);
    std::size_t toPos = upperAfter.find(" TO ");
    if (toPos == std::string::npos) toPos = upperAfter.find(" TO");
    if (toPos == std::string::npos) { currLine++; return json(); }

    std::string initStr = trim(afterEq.substr(0, toPos));
    std::string endPart = trim(afterEq.substr(toPos + 3));

    std::string stepStr = "1";
    std::string upperEnd = toUpper(endPart);
    std::size_t stepPos = upperEnd.find(" STEP ");
    if (stepPos == std::string::npos) stepPos = upperEnd.find(" STEP");
    if (stepPos != std::string::npos) {
        stepStr = trim(endPart.substr(stepPos + 5));
        endPart = trim(endPart.substr(0, stepPos));
    }

    text = initStr; pos = 0;
    json initExpr = expression();
    variables[idxName] = typeOf(initExpr);

    text = endPart; pos = 0;
    json endExpr = expression();

    json loopIndex = {
        {"type", "variable-reference"},
        {"variable-name", idxName},
        {"variable-type", variables[idxName]},
        {"variable-usage", "lvalue"}
    };

    json initAssign = {
        {"type", "assignment"},
        {"assignment-type", typeOf(initExpr)},
        {"variable", idxName},
        {"expression", initExpr}
    };

    json indexForCond = {
        {"type", "variable-reference"},
        {"variable-name", idxName},
        {"variable-type", variables[idxName]},
        {"variable-usage", "rvalue"}
    };
    json endCond = makeBinaryOperation("<=", indexForCond, endExpr);

    json stepExpr;
    if (stepStr == "1") {
        stepExpr = {{"type","literal-constant"},{"constant-type","integer"},{"constant-value",1}};
    } else {
        text = stepStr; pos = 0;
        stepExpr = expression();
    }
    json passNext = {
        {"type", "assignment-sum"},
        {"assignment-type", typeOf(stepExpr)},
        {"variable", idxName},
        {"expression", stepExpr}
    };

    json body = json::array();
    currLine++;
    while (currLine < lines.size()) {
        std::string s = trim(getCurrentLine());
        std::string u = toUpper(s);
        if (u.rfind("NEXT", 0) == 0) { currLine++; break; }
        json st = statement();
        if (!st.is_null() && !st.empty()) body.push_back(st);
    }

    return {
        {"type", "loop-statement"},
        {"loop-index", loopIndex},
        {"loop-initialization", initAssign},
        {"end-condition", endCond},
        {"loop-pass-to-next-iteration", passNext},
        {"loop-body", {{"type","compound-statement"},{"statements", body}}}
    };
}

json parseSubStatement() {
    std::string line = trim(getCurrentLine());
    std::string rest = trim(line.substr(3));

    std::string name = rest;
    std::vector<std::string> paramNames;
    std::size_t lp = rest.find('(');
    if (lp != std::string::npos) {
        name = trim(rest.substr(0, lp));
        std::size_t rp = rest.rfind(')');
        std::string params = (rp != std::string::npos && rp > lp)
            ? rest.substr(lp + 1, rp - lp - 1) : "";
        std::size_t start = 0;
        while (start < params.size()) {
            std::size_t comma = params.find(',', start);
            std::string p = trim(params.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
            if (!p.empty()) paramNames.push_back(p);
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
    } else {
        name = trim(rest);
    }

    json args = json::array();
    for (const auto& p : paramNames) {
        args.push_back({
            {"type", "declarator"},
            {"variable-type", "unknown"},
            {"variable-name", p},
            {"reference", false}
        });
    }

    json body = json::array();
    currLine++;
    while (currLine < lines.size()) {
        std::string s = trim(getCurrentLine());
        std::string u = toUpper(s);
        if (u == "END SUB" || u == "ENDSUB") { currLine++; break; }
        json st = statement();
        if (!st.is_null() && !st.empty()) body.push_back(st);
    }

    return {
        {"type", "subroutine-declaration"},
        {"subroutine-name", name},
        {"result-type", "void"},
        {"arguments-declarators", args},
        {"constant-section", json::array()},
        {"type-section", json::array()},
        {"variables-section", json::array()},
        {"subroutines-section", json::array()},
        {"subroutine-body", {{"type","compound-statement"},{"statements", body}}}
    };
}

json parseFunctionStatement() {
    std::string line = trim(getCurrentLine());
    std::string rest = trim(line.substr(8));

    std::string name = rest;
    std::vector<std::string> paramNames;
    std::size_t lp = rest.find('(');
    if (lp != std::string::npos) {
        name = trim(rest.substr(0, lp));
        std::size_t rp = rest.rfind(')');
        std::string params = (rp != std::string::npos && rp > lp)
            ? rest.substr(lp + 1, rp - lp - 1) : "";
        std::size_t start = 0;
        while (start < params.size()) {
            std::size_t comma = params.find(',', start);
            std::string p = trim(params.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
            if (!p.empty()) paramNames.push_back(p);
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
    } else {
        name = trim(rest);
    }

    json args = json::array();
    for (const auto& p : paramNames) {
        args.push_back({
            {"type", "declarator"},
            {"variable-type", "unknown"},
            {"variable-name", p},
            {"reference", false}
        });
    }

    json body = json::array();
    currLine++;
    while (currLine < lines.size()) {
        std::string s = trim(getCurrentLine());
        std::string u = toUpper(s);
        if (u == "END FUNCTION" || u == "ENDFUNCTION") { currLine++; break; }
        json st = statement();
        if (!st.is_null() && !st.empty()) body.push_back(st);
    }

    std::string fnResultType = "unknown";
    for (const auto& st : body) {
        if (st.is_object() &&
            st.contains("type") && st["type"] == "return-statement" &&
            st.contains("expression") && !st["expression"].is_null()) {
            fnResultType = typeOf(st["expression"]);
        }
    }

    return {
        {"type", "subroutine-declaration"},
        {"subroutine-name", name},
        {"result-type", fnResultType},
        {"arguments-declarators", args},
        {"constant-section", json::array()},
        {"type-section", json::array()},
        {"variables-section", json::array()},
        {"subroutines-section", json::array()},
        {"subroutine-body", {{"type","compound-statement"},{"statements", body}}}
    };
}

json parseReturnStatement() {
    std::string line = trim(getCurrentLine());
    std::string rest = trim(line.substr(6));

    json expr = json();
    if (!rest.empty()) {
        text = rest; pos = 0;
        expr = expression();
    }

    currLine++;
    return {
        {"type", "return-statement"},
        {"expression", expr},
        {"the-last-statement", true}
    };
}

json statement() {
    std::string line = getCurrentLine();
    std::string trimmed = trim(line);

    if (startsWithWord(trimmed, "IF")) {
        return parseIfStatement();
    }
    if (startsWithWord(trimmed, "WHILE")) {
        return parseWhileStatement();
    }
    if (startsWithWord(trimmed, "FOR")){
        return parseForStatement();
    }
    if (startsWithWord(trimmed, "SUB")){
        return parseSubStatement();
    }
    if (startsWithWord(trimmed, "FUNCTION")){
        return parseFunctionStatement();
    }
    if (startsWithWord(trimmed, "RETURN")){
        return parseReturnStatement();
    }

    static const std::vector<std::string> assignOps = {
        "»>=", "«=", "»=",
        "+=", "-=", "*=", "/=", "\\=", "^=", "&=", "|=",
        "MOD=", "DIV=", "SHL=", "SHR=", "SAR=", "SHRLOG=", "AND=", "OR=", "XOR=",
        "="
    };

    std::size_t assignPos = std::string::npos;
    std::string assignOp;
    bool inString = false;

    for (std::size_t i = 0; i < trimmed.size(); ++i) {
        if (trimmed[i] == '"') { inString = !inString; continue; }
        if (inString) continue;

        for (const std::string& op : assignOps) {
            if (trimmed.compare(i, op.size(), op) != 0) continue;

            if (op == "=") {
                if (i + 1 < trimmed.size() && trimmed[i + 1] == '=') break;
                if (i > 0 && (trimmed[i - 1] == '!' || trimmed[i - 1] == '<' ||
                              trimmed[i - 1] == '>' || trimmed[i - 1] == '=')) break;
            }
            assignPos = i;
            assignOp = op;
            break;
        }
        if (assignPos != std::string::npos) break;
    }

    if (assignPos == std::string::npos) {
        text = trimmed;
        pos = 0;
        json expr = expression();
        if (expr.is_null() || expr.empty()){
        currLine++;
        return json();
    }
        currLine++;
        return {
            {"type", "expression-statement"},
            {"expression", expr}
        };
    }

    std::string varName = trim(trimmed.substr(0, assignPos));
    if (startsWithWord(varName, "LET")) {
        varName = trim(varName.substr(3));
    }

    text = trim(trimmed.substr(assignPos + assignOp.size()));
    pos = 0;
    json expr = expression();
    if (expr.is_null() || expr.empty()){
        currLine++;
        return json();
    }
    currLine++;
    std::string exprType = typeOf(expr);
    variables[varName] = exprType;

    std::string assignType = "assignment";
    if (assignOp == "+=") assignType = "assignment-sum";
    else if (assignOp == "-=") assignType = "assignment-difference";
    else if (assignOp == "*=") assignType = "assignment-product";
    else if (assignOp == "/=") assignType = "assignment-quotient";
    else if (assignOp == "\\=" || assignOp == "DIV=") assignType = "assignment-integer-quotient";
    else if (assignOp == "MOD=") assignType = "assignment-modulo";
    else if (assignOp == "^=") assignType = "assignment-power";
    else if (assignOp == "&=" || assignOp == "AND=") assignType = "assignment-bitwise-and";
    else if (assignOp == "|=" || assignOp == "OR=") assignType = "assignment-bitwise-or";
    else if (assignOp == "XOR=") assignType = "assignment-bitwise-xor";
    else if (assignOp == "«=" || assignOp == "SHL=") assignType = "assignment-bitwise-shift-left";
    else if (assignOp == "»=" || assignOp == "SHR=" || assignOp == "SAR=")
        assignType = "assignment-arithmetic-bitwise-shift-right";
    else if (assignOp == "»>=" || assignOp == "SHRLOG=")
        assignType = "assignment-logic-bitwise-shift-right";

    return {
        {"type", assignType},
        {"assignment-type", exprType},
        {"variable", varName},
        {"expression", expr}
    };
}

int main(int argc, char* argv[]) {
    if (argc < 2) return 1;

    std::ifstream input(argv[1]);
    if (!input) return 1;
    std::string line;
    while (std::getline(input, line)) {
        std::size_t first = line.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) continue;
        std::size_t last = line.find_last_not_of(" \t\r\n");
        line = line.substr(first, last - first + 1);

        if (line.empty() || line[0] == '\'') continue;

        if (isDigit(line[0])) {
            std::size_t sp = line.find_first_of(" \t");
            if (sp == std::string::npos) continue;
            line = line.substr(sp);
            std::size_t f2 = line.find_first_not_of(" \t");
            if (f2 == std::string::npos) continue;
            line = line.substr(f2);
        }

        lines.push_back(line);
    }

    currLine = 0;
    pos = 0;
    variables.clear();

    json statements = json::array();
    while (currLine < lines.size()) {
        std::size_t before = currLine;
        json stmt = statement();
        if (!stmt.is_null() && !stmt.empty()) {
            statements.push_back(stmt);
        }
        if (currLine == before) currLine++;
    }

    json program = {
        {"type", "basic-program"},
        {"statements", statements}
    };

    std::ofstream output("output.json");
    output << program.dump(2) << '\n';
    return 0;
}