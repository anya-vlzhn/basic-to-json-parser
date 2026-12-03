#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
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

void spaces() {
    while (pos < text.size() &&
           (text[pos] == ' ' || text[pos] == '\n' || text[pos] == '\r' ||
            text[pos] == '\n'))
        ++pos;
}

std::string typeOf(const json& value) {
    if (value.contains("result-type")) return value["result-type"];
    if (value["type"] == "variable") return variables[value["name"]];
    return value["constant-type"];
}

bool isWordOperator(const std::string& op) {
    if (pos + op.size() > text.size()) return false;
    for (std::size_t i = 0; i < op.size(); ++i) {
        char c = text[pos + i];
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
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
    return true;
}

json expression();
json logicalOrExpression();
json pointerExpression();
json unaryExpression();
json statement();
json parseIfStatement();
json parseWhileStatement();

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
        nodeType = "difference";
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
                                 : (bitwise || op == "\\" || op == "DIV" ||
                                            op == "MOD"
                                        ? "int"
                                        : (op == "/" || leftType == "real" ||
                                                   rightType == "real"
                                               ? "real" : "integer"));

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
       (potentialType == "int" || potentialType == "real" || 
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
        std::string value = text.substr(start, pos - start);
        if (pos < text.size()) ++pos;
        return {{"type", "literal-constant"}, {"constant-type", "string"},
                {"constant-value", value}};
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
    return {{"type", "variable"}, {"name", name}};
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
                        ++pos; // пропускаем ','
                        spaces();
                    } else {
                        break;
                    }
                }
            }
            if (pos < text.size() && text[pos] == ')') ++pos;
            
            std::string funcName = "unknown";
            if (value.contains("name") && value["name"].is_string()) {
                funcName = value["name"].get<std::string>();
            }
            
            value = {
                {"type", "function-call"},
                {"function-name", funcName},
                {"result-type", "unknown"},
                {"arguments", args}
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
    json left = postfixExpression();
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
    return pointerExpression();
}

json multiplicativeExpression() {
    json left = unaryExpression();
    while (true) {
        spaces();
        std::string op;
        if (pos < text.size() &&
            (text[pos] == '*' || text[pos] == '/' || text[pos] == '\\')) {
            op.assign(1, text[pos++]);
        } else if (isWordOperator("MOD")) {
            op = "MOD";
            pos += op.size();
        } else if (isWordOperator("DIV")) {
            op = "DIV";
            pos += op.size();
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
        else if (pos < text.size() && text[pos] == '=') op = "=";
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
            (pos + 1 < text.size() && text[pos + 1] == '&'))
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

json statement() {
    std::string line = getCurrentLine();
    spaces();
    
    if (line.substr(0, 2) == "IF") {
        return parseIfStatement();
    }
    else if (line.substr(0, 5) == "WHILE") {
        return parseWhileStatement();
    }
    else {
        std::size_t equalsPos = line.find('=');
        if (equalsPos != std::string::npos && 
           (equalsPos + 1 >= line.size() || line[equalsPos + 1] != '=')) {
            
            std::string varName = line.substr(0, equalsPos);
            std::size_t first = varName.find_first_not_of(" \t");
            if (first != std::string::npos) {
                std::size_t last = varName.find_last_not_of(" \t");
                varName = varName.substr(first, (last - first + 1));
            } else {
                varName = "";
            }

            if (varName.substr(0, 3) == "LET") {
                varName = varName.substr(3);
                first = varName.find_first_not_of(" \t");
                if (first != std::string::npos) varName = varName.substr(first);
                else varName = "";
            }
            
            text = line.substr(equalsPos + 1);
            first = text.find_first_not_of(" \t");
            if (first != std::string::npos) {
                text = text.substr(first); 
            } else {
                text = "";
            }
            pos = 0;
            json expr = expression();
            currLine++;
            return {
                {"type", "assignment"},
                {"assignment-type", typeOf(expr)},
                {"variable", varName},
                {"expression", expr}
            };
        } 
        else {
            text = line;
            std::size_t first = text.find_first_not_of(" \t");
            if (first != std::string::npos) text = text.substr(first);
            pos = 0;
            json expr = expression();
            currLine++;
            return {
                {"type", "expression-statement"},
                {"expression", expr}
            };
        }
    }
}


json parseIfStatement() {
    std::string line = getCurrentLine();
    
    // 1. Парсим условие
    std::string conditionStr = line.substr(2, line.find("THEN") - 2);
    text = conditionStr; pos = 0;
    json condition = expression();
    
    json ifTrueBlock = json::array();
    json ifFalseBlock = json::array();
    bool inElse = false;
    
    currLine++;
    
    while (currLine < lines.size()) {
        std::string currStr = getCurrentLine();
        
        if (currStr == "ELSE") { inElse = true; currLine++; continue; }
        if (currStr == "ENDIF" || currStr == "END IF") { currLine++; break; }
        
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
    std::string line = getCurrentLine();
    std::string conditionStr = line.substr(5);
    text = conditionStr; pos = 0;
    json condition = expression();
    
    json loopBody = json::array();
    currLine++;
    
    while (currLine < lines.size()) {
        std::string currStr = getCurrentLine();
        
        if (currStr == "WEND" || currStr == "END WHILE") { currLine++; break; }
        json innerStmt = statement(); 
        loopBody.push_back(innerStmt);
    }
    return {
        {"type", "loop-statement"},
        {"begin-condition", condition},
        {"loop-body", {{"type", "compound-statement"}, {"statements", loopBody}}}
    };
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Usage: basic2json <input.bas>\n";
        return 1;
    }

    std::ifstream input(argv[1]);
    std::string line;
    while (std::getline(input, line)) {
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        line.erase(line.find_last_not_of(" \t\r\n") + 1);

        if (line.empty() || line[0] == '\'') 
            continue;
        if (isdigit(line[0])) {
            std::size_t space_pos = line.find(' ');
            if (space_pos != std::string::npos) {
                line = line.substr(space_pos);
                line.erase(0, line.find_first_not_of(" \t"));
            }
        }
        lines.push_back(line);
    }

    json statements = json::array();
    while (currLine < lines.size()) {
        statements.push_back(statement()); 
    }
    json program = {
        {"type", "basic-program"},
        {"statements", statements}
    };
    std::ofstream output("output.json");
    output << program.dump(2) << '\n';
    return 0;
}