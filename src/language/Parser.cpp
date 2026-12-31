#include "Parser.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <unordered_set>

#include "ASTNode.h"
#include "ParseError.h"
#include "Tokeniser.h"

std::string describeToken(Token token) {
    if (token.type == TokenType::FileEnd) {
        return "end of file";
    }

    if (token.type == TokenType::LineBreak) {
        return "end of line";
    }

    if (token.type == TokenType::WhiteSpace) {
        return "whitespace";
    }

    return "'" + token.value + "'";
}

std::string describeTokenType(TokenType type) {
    switch (type) {
        case TokenType::FileEnd:
            return "end of file";
        case TokenType::LineBreak:
            return "end of line";
        case TokenType::WhiteSpace:
            return "whitespace";
        case TokenType::Colon:
            return "':'";
        case TokenType::OpenCurlyBrace:
            return "'{'";
        case TokenType::CloseCurlyBrace:
            return "'}'";
        case TokenType::OpenParenthesis:
            return "'('";
        case TokenType::CloseParenthesis:
            return "')'";
        case TokenType::Comma:
            return "','";
        case TokenType::Equals:
            return "'='";
        case TokenType::Caret:
            return "'^'";
        case TokenType::Asterisk:
            return "'*'";
        case TokenType::ForwardSlash:
            return "'/'";
        case TokenType::Plus:
            return "'+'";
        case TokenType::Minus:
            return "'-'";
        case TokenType::IntegerLiteral:
            return "integer literal";
        case TokenType::FloatLiteral:
            return "float literal";
        case TokenType::StringLiteral:
            return "string literal";
        case TokenType::ObjectType:
            return "object type";
        case TokenType::Identifier:
            return "identifier";
        default:
            return "token";
    }
}

Parser::Parser(std::vector<Token> tokens, std::string sourceFile) : tokens(tokens) {
    expressionOperators = {
        {"+", {10, 11}},
        {"-", {10, 11}},
        {"*", {20, 21}},
        {"/", {20, 21}},
        {"^", {30, 30}}
    };

    if (!sourceFile.empty()) {
        std::filesystem::path path(sourceFile);
        basePath = path.parent_path().string();
        activeFiles.push_back(std::filesystem::weakly_canonical(path).string());
    }
}

std::unique_ptr<ProgramNode> Parser::parse() {
    pos = 0;

    auto program = parseProgram();
    resolvePreloads(program.get());
    return program;
}

namespace {
std::vector<Token> tokenisePreloadedFile(const std::string& text) {
    std::string source = text;
    for (char& c : source)
        if (c == '\t' || c == '\r') c = ' ';

    Tokeniser tokeniser(source);
    tokeniser.tokenise(false);
    std::vector<Token> tokens = tokeniser.getTokens();

    const Token& end = tokens.back();
    if (end.pos < source.size())
        throw ParseError{end, "Unrecognised character in preloaded file"};

    return tokens;
}
}

void Parser::resolvePreloads(ProgramNode* program) {
    std::vector<std::unique_ptr<ASTNode>> expanded;

    for (auto& child : program->children) {
        if (child->getType() != ASTNodeType::PreloadDeclaration) {
            expanded.push_back(std::move(child));
            continue;
        }

        auto* preload = static_cast<PreloadDeclarationNode*>(child.get());
        for (const PreloadFile& file : preload->files) {
            std::filesystem::path fullPath = std::filesystem::path(basePath) / file.path;
            std::string canonical = std::filesystem::weakly_canonical(fullPath).string();

            if (std::find(activeFiles.begin(), activeFiles.end(), canonical) != activeFiles.end())
                continue;

            std::ifstream stream(fullPath);
            if (!stream)
                throw ParseError{file.token, "Could not open preloaded file '" + file.path + "'"};

            std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
            std::vector<Token> includedTokens = tokenisePreloadedFile(text);

            activeFiles.push_back(canonical);
            Parser includedParser(includedTokens, canonical);
            includedParser.activeFiles = activeFiles;
            std::unique_ptr<ProgramNode> included = includedParser.parse();
            activeFiles = includedParser.activeFiles;

            for (auto& includedChild : included->children) {
                ASTNodeType type = includedChild->getType();
                if (type == ASTNodeType::SceneDeclaration ||
                    type == ASTNodeType::InterpolationDeclaration) {
                    expanded.push_back(std::move(includedChild));
                }
            }
        }
    }

    program->children = std::move(expanded);
}

std::unique_ptr<ProgramNode> Parser::parseProgram() {
    auto program = std::make_unique<ProgramNode>();

    while (pos < tokens.size()) {
        skipSeparators();

        if (pos >= tokens.size() || peek().type == TokenType::FileEnd)
            break;

        program->children.push_back(parseTopLevelStatement());
    }

    return program;
}

std::unique_ptr<ASTNode> Parser::parseTopLevelStatement() {
    if (peek().value == "PRELOAD")
        return parsePreloadDeclaration();
    
    if (peek().value == "SETTINGS") 
        return parseSettingsDeclaration();

    if (peek().value == "SCENE")
        return parseSceneDeclaration();

    if (peek().value == "play")
        return parsePlayAction();
    
    throw ParseError{peek(), "Expected PRELOAD, SETTINGS, SCENE, or play, got " + describeToken(peek())};
}

std::unique_ptr<ExpressionNode> Parser::parseExpression(int minBinding) {
    auto left = parseUnaryExpression();

    static const std::unordered_set<std::string> units = {
        "fps", "ms", "s", "deg", "rad"
    };

    while (true) {
        if (peek().type == TokenType::LineBreak ||
            peek().type == TokenType::Comma ||
            peek().type == TokenType::FileEnd ||
            peek().value == "}" ||
            peek().value == ")") {
            break;
        }

        if (peek().type == TokenType::Identifier &&
            units.contains(peek().value)) {

            auto unit = std::make_unique<UnitExpressionNode>();
            unit->value = std::move(left);
            unit->unit = consume().value;

            left = std::move(unit);
            continue;
        }

        auto operatorEntry = expressionOperators.find(peek().value);

        if (operatorEntry == expressionOperators.end())
            break;

        OperatorInfo info = operatorEntry->second;

        if (info.leftBinding <= minBinding)
            break;

        Token operation = consume();

        auto right = parseExpression(info.rightBinding);

        auto binary = std::make_unique<BinaryExpressionNode>();
        binary->operation = operation.value;
        binary->left = std::move(left);
        binary->right = std::move(right);

        left = std::move(binary);
    }

    return left;
}

std::unique_ptr<ExpressionNode> Parser::parseUnaryExpression() {
    if (peek().type == TokenType::Minus ||
        peek().type == TokenType::Plus) {

        Token operation = consume();

        auto unary = std::make_unique<UnaryExpressionNode>();
        unary->operation = operation.value;
        unary->operand = parseUnaryExpression();

        return unary;
    }

    return parsePrimaryExpression();
}

std::unique_ptr<ExpressionNode> Parser::parsePrimaryExpression() {
    std::unique_ptr<ExpressionNode> primary;

    if (peek().value == "{") {
        if (isObjectExpressionStart())
            primary = parseObjectExpression();
        else
            primary = parseTupleExpression();
    } else if (peek().type == TokenType::IntegerLiteral) {
        primary = parseIntegerLiteral();
    } else if (peek().type == TokenType::FloatLiteral) {
        primary = parseFloatLiteral();
    } else if (peek().type == TokenType::StringLiteral) {
        primary = parseStringLiteral();
    } else if (peek().type == TokenType::Identifier) {
        primary = parseIdentifierExpression();
    } else if (peek().type == TokenType::OpenParenthesis) {
        consume();
        primary = parseExpression();
        consume(TokenType::CloseParenthesis);
    } else {
        throw ParseError{peek(), "Expected expression, got " + describeToken(peek())};
    }

    while (peek().type == TokenType::OpenParenthesis) {
        auto call = std::make_unique<FunctionCallExpressionNode>();
        call->callee = std::move(primary);

        consume(TokenType::OpenParenthesis);

        while (peek().value != ")") {
            skipSeparators();

            if (peek().value == ")")
                break;

            call->arguments.push_back(parseExpression());
        }

        consume(TokenType::CloseParenthesis);

        primary = std::move(call);
    }

    return primary;
}

std::unique_ptr<IntegerLiteralNode> Parser::parseIntegerLiteral() {
    Token token = consume();

    auto literal = std::make_unique<IntegerLiteralNode>();
    literal->token = token;
    literal->value = std::stod(token.value);
    literal->isInteger = true;

    return literal;
}

std::unique_ptr<FloatLiteralNode> Parser::parseFloatLiteral() {
    Token token = consume();

    auto literal = std::make_unique<FloatLiteralNode>();
    literal->token = token;
    literal->value = std::stod(token.value);

    return literal;
}

std::unique_ptr<StringLiteralNode> Parser::parseStringLiteral() {
    Token token = consume();

    auto literal = std::make_unique<StringLiteralNode>();
    literal->token = token;
    literal->value = token.value;

    return literal;
}

std::unique_ptr<IdentifierNode> Parser::parseIdentifierExpression() {
    Token token = consume();

    auto identifier = std::make_unique<IdentifierNode>();
    identifier->token = token;
    identifier->name = token.value;

    return identifier;
}

std::unique_ptr<ObjectExpressionNode> Parser::parseObjectExpression() {
    auto objectExpression = std::make_unique<ObjectExpressionNode>();

    objectExpression->token = consume("{");

    while (pos < tokens.size() && peek().value != "}") {
        while (pos < tokens.size() &&
               (peek().type == TokenType::Comma ||
                peek().type == TokenType::LineBreak)) {
            consume();
        }

        if (pos >= tokens.size())
            break;

        if (peek().value == "}")
            break;

        if (peek().type != TokenType::Identifier)
            throw ParseError{peek(), "Expected identifier, got " + describeToken(peek())};

        Token parameterName = consume();

        consume(":");

        if (isFunctionLiteralStart()) {
            objectExpression->properties[parameterName.value] = parseFunctionLiteral();
        } else {
            objectExpression->properties[parameterName.value] = parseExpression();
        }
    }

    consume("}");

    return objectExpression;
}

std::unique_ptr<FunctionLiteralNode> Parser::parseFunctionLiteral() {
    auto function = std::make_unique<FunctionLiteralNode>();

    function->token = peek();
    function->functionName = consume(TokenType::Identifier).value;

    consume(TokenType::OpenParenthesis);
    function->parameter = consume(TokenType::Identifier).value;
    consume(TokenType::CloseParenthesis);

    consume("=");
    function->body = parseExpression();

    return function;
}

std::unique_ptr<TupleExpressionNode> Parser::parseTupleExpression() {
    auto tuple = std::make_unique<TupleExpressionNode>();

    tuple->token = consume("{");

    skipSeparators();

    while (pos < tokens.size() && peek().value != "}") {
        tuple->elements.push_back(parseExpression());

        skipSeparators();
    }

    consume("}");

    return tuple;
}

bool Parser::isFunctionLiteralStart() {
    if (peek().type != TokenType::Identifier || peek(1).value != "(")
        return false;

    int depth = 0;
    int i = pos + 1;

    for (; i < tokens.size(); i++) {
        if (tokens[i].value == "(") depth++;
        else if (tokens[i].value == ")") {
            depth--;
            if (depth == 0) break;
        }
    }

    return i + 1 < tokens.size() && tokens[i + 1].value == "=";
}

bool Parser::isObjectExpressionStart() {
    if (peek().value != "{")
        return false;

    if (peek(1).value == "}")
        return true;

    return peek(1).type == TokenType::Identifier &&
           peek(2).value == ":";
}

bool Parser::isStatementEnd() {
    Token token = peek();

    return token.type == TokenType::LineBreak ||
           token.type == TokenType::Comma ||
           token.type == TokenType::FileEnd ||
           token.value == "}";
}

void Parser::skipSeparators() {
    while (pos < tokens.size() &&
           (peek().type == TokenType::LineBreak ||
            peek().type == TokenType::Comma)) {
        consume();
    }
}

std::unique_ptr<SceneDeclarationNode> Parser::parseSceneDeclaration() {
    auto scene = std::make_unique<SceneDeclarationNode>();

    scene->token = consume("SCENE");

    scene->name = consume(TokenType::Identifier).value;

    consume(":");
    consume("{");

    skipSeparators();

    while (pos < tokens.size() && peek().value != "}") {
        scene->children.push_back(parseSceneStatement());

        skipSeparators();
    }

    consume("}");

    return scene;
}

std::unique_ptr<InterpolationDeclarationNode> Parser::parseInterpolationDeclaration() {
    auto interpolation = std::make_unique<InterpolationDeclarationNode>();

    interpolation->token = consume("INTERPOLATION");

    interpolation->name = consume(TokenType::Identifier).value;

    consume(":");
    consume("{");

    skipSeparators();

    consume("function");
    consume(":");

    auto literal = parseFunctionLiteral();

    interpolation->functionName = literal->functionName;
    interpolation->parameter = literal->parameter;
    interpolation->function = std::move(literal->body);

    skipSeparators();

    consume("}");

    return interpolation;
}

std::unique_ptr<ObjectDeclarationNode> Parser::parseObjectDeclaration() {
    auto object = std::make_unique<ObjectDeclarationNode>();

    object->token = peek();
    object->objectType = consume(TokenType::ObjectType).value;
    object->name = consume(TokenType::Identifier).value;

    consume(":");

    object->properties = parseObjectExpression();

    return object;
}

std::unique_ptr<ASTNode> Parser::parseSceneStatement() {
    static const std::unordered_set<std::string> actionKeywords = {
        "fadeIn", "fadeOut", "rotate", "move", "scale", "show", "edit", "wait"
    };

    if (peek().value == "INTERPOLATION")
        return parseInterpolationDeclaration();

    if (peek().type == TokenType::ObjectType)
        return parseObjectDeclaration();

    if (actionKeywords.contains(peek().value))
        return parseAction();

    throw ParseError{peek(), "Expected object type, or action, got " + describeToken(peek())};
}

std::unique_ptr<ASTNode> Parser::parseAction() {
    if (peek().value == "fadeIn" || peek().value == "fadeOut")
        return parseFadeAction();

    if (peek().value == "rotate")
        return parseRotateAction();

    if (peek().value == "move")
        return parseMoveAction();

    if (peek().value == "scale")
        return parseScaleAction();

    if (peek().value == "show")
        return parseShowAction();

    if (peek().value == "edit")
        return parseEditAction();

    if (peek().value == "wait")
        return parseWaitAction();

    throw ParseError{peek(), "Expected fadeIn, fadeOut, rotate, move, scale, show, edit, or wait, got " + describeToken(peek())};
}

void Parser::parseInterpolationMapEntries(const std::string& prefix,
                                         std::unordered_map<std::string, std::string>& result) {
    while (pos < tokens.size() && peek().value != "}") {
        if (peek().type == TokenType::Comma || peek().type == TokenType::LineBreak) {
            consume();
            continue;
        }

        if (peek().value == "}")
            break;

        if (peek().type != TokenType::Identifier)
            throw ParseError{peek(), "Expected interpolation key, got " + describeToken(peek())};

        std::string key = consume().value;
        consume(":");

        std::string fullKey = prefix.empty() ? key : prefix + "." + key;

        if (peek().value == "{") {
            consume("{");
            parseInterpolationMapEntries(fullKey, result);
            continue;
        }

        if (peek().type != TokenType::Identifier) {
            throw ParseError{peek(), "Expected interpolation name, got " + describeToken(peek())};
        }

        result[fullKey] = consume().value;
        skipSeparators();
    }

    if (peek().value != "}") {
        throw ParseError{peek(), "Expected '}', got " + describeToken(peek())};
    }

    consume("}");
}

std::unordered_map<std::string, std::string> Parser::parseInterpolationMap() {
    std::unordered_map<std::string, std::string> result;
    Token openBrace = consume("{");

    parseInterpolationMapEntries("", result);

    if (result.empty())
        throw ParseError{openBrace, "Interpolation map cannot be empty"};

    return result;
}

std::unique_ptr<PlayActionNode> Parser::parsePlayAction() {
    auto action = std::make_unique<PlayActionNode>();

    action->token = consume("play");

    action->scene = consume(TokenType::Identifier).value;

    return action;
}

std::unique_ptr<FadeActionNode> Parser::parseFadeAction() {
    auto action = std::make_unique<FadeActionNode>();

    Token keyword = consume();

    action->token = keyword;
    action->isFadeIn = keyword.value == "fadeIn";
    action->object = consume(TokenType::Identifier).value;

    if (peek().value == "over") {
        consume("over");
        action->duration = parseExpression();
    }

    if (peek().value == "using") {
        consume("using");
        action->interpolation = consume(TokenType::Identifier).value;
    }

    return action;
}

std::unique_ptr<RotateActionNode> Parser::parseRotateAction() {
    auto action = std::make_unique<RotateActionNode>();

    action->token = peek();
    consume("rotate");

    action->object = consume(TokenType::Identifier).value;

    if (peek().value == "{")
        action->amount = parseObjectExpression();
    else if (!isStatementEnd())
        action->amount = parseExpression();

    if (peek().value == "over") {
        consume("over");
        action->duration = parseExpression();
    }

    if (peek().value == "using") {
        consume("using");
        if (peek().value == "{")
            action->interpolationMap = parseInterpolationMap();
        else
            action->interpolation = consume(TokenType::Identifier).value;
    }

    return action;
}

std::unique_ptr<MoveActionNode> Parser::parseMoveAction() {
    auto action = std::make_unique<MoveActionNode>();

    action->token = peek();
    consume("move");

    action->object = consume(TokenType::Identifier).value;

    if (peek().value == "{")
        action->amount = parseObjectExpression();
    else if (!isStatementEnd())
        action->amount = parseExpression();

    if (peek().value == "over") {
        consume("over");
        action->duration = parseExpression();
    }

    if (peek().value == "using") {
        consume("using");
        if (peek().value == "{")
            action->interpolationMap = parseInterpolationMap();
        else
            action->interpolation = consume(TokenType::Identifier).value;
    }

    return action;
}

std::unique_ptr<ScaleActionNode> Parser::parseScaleAction() {
    auto action = std::make_unique<ScaleActionNode>();

    action->token = peek();
    consume("scale");

    action->object = consume(TokenType::Identifier).value;

    if (peek().value == "{")
        action->amount = parseObjectExpression();
    else if (!isStatementEnd())
        action->amount = parseExpression();

    if (peek().value == "over") {
        consume("over");
        action->duration = parseExpression();
    }

    if (peek().value == "using") {
        consume("using");
        if (peek().value == "{")
            action->interpolationMap = parseInterpolationMap();
        else
            action->interpolation = consume(TokenType::Identifier).value;
    }

    return action;
}

std::unique_ptr<ShowActionNode> Parser::parseShowAction() {
    auto action = std::make_unique<ShowActionNode>();

    action->token = peek();
    consume("show");

    action->object = consume(TokenType::Identifier).value;

    if (peek().value == "over") {
        consume("over");
        action->duration = parseExpression();
    }

    if (peek().value == "using") {
        consume("using");
        action->interpolation = consume(TokenType::Identifier).value;
    }

    return action;
}

std::unique_ptr<EditActionNode> Parser::parseEditAction() {
    auto action = std::make_unique<EditActionNode>();

    action->token = peek();
    consume("edit");

    action->object = consume(TokenType::Identifier).value;

    if (peek().value == "{")
        action->properties = parseObjectExpression();

    if (peek().value == "over") {
        consume("over");
        action->duration = parseExpression();
    }

    if (peek().value == "using") {
        consume("using");
        if (peek().value == "{")
            action->interpolationMap = parseInterpolationMap();
        else
            action->interpolation = consume(TokenType::Identifier).value;
    }

    return action;
}

std::unique_ptr<WaitActionNode> Parser::parseWaitAction() {
    auto action = std::make_unique<WaitActionNode>();

    action->token = peek();
    consume("wait");

    if (!isStatementEnd())
        action->duration = parseExpression();

    return action;
}

std::unique_ptr<PreloadDeclarationNode> Parser::parsePreloadDeclaration() {
    auto preload = std::make_unique<PreloadDeclarationNode>();

    preload->token = consume("PRELOAD");
    consume(":");
    consume("{");

    skipSeparators();

    while (peek().value != "}") {
        Token file = consume(TokenType::StringLiteral);

        int extensionPosition = file.value.find_last_of('.');
        if (extensionPosition < 0 || file.value.substr(extensionPosition) != ".irt")
            throw ParseError{file, "Expected .irt file path, got " + describeToken(file)};

        preload->files.push_back(PreloadFile{file, file.value});

        skipSeparators();
    }

    consume("}");

    return preload;
}

std::unique_ptr<SettingsDeclarationNode> Parser::parseSettingsDeclaration() {
    auto settings = std::make_unique<SettingsDeclarationNode>();

    settings->token = consume("SETTINGS");
    consume(":");

    settings->value = parseObjectExpression();

    skipSeparators();

    return settings;
}

Token Parser::peek() {
    if (pos >= tokens.size())
        return Token(TokenType::FileEnd, "", 0, 0, 0);

    return tokens[pos];
}

Token Parser::peek(int distance) {
    if (pos + distance >= tokens.size())
        return Token(TokenType::FileEnd, "", 0, 0, 0);

    return tokens[pos + distance];
}

Token Parser::consume() {
    return tokens[pos++];
}

Token Parser::consume(std::string expected) {
    Token token = peek();
    if (pos >= tokens.size() || token.value != expected) {
        throw ParseError{token, "Expected '" + expected + "', got " + describeToken(token)};
    }

    return tokens[pos++];
}

Token Parser::consume(TokenType expected) {
    Token token = peek();
    if (pos >= tokens.size() || token.type != expected) {
        throw ParseError{token, "Expected " + describeTokenType(expected) + ", got " + describeToken(token)};
    }

    return tokens[pos++];
}
