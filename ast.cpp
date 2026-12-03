#include "ast.h"
#include <sstream>

namespace cinza {

// ============================================================================
// TYPE IMPLEMENTATION
// ============================================================================

// r: i64, string, f64, bool, list<T>, dict<K,V>, pair<F,S> ...
std::string Type::toString() const { 
    switch (kind) {
        case Kind::I32: return "i32";
        case Kind::I64: return "i64";
        case Kind::F32: return "f32";
        case Kind::F64: return "f64";
        case Kind::STRING: return "string";
        case Kind::BOOL: return "bool";
        case Kind::VOID: return "void";
        case Kind::VAR: return "var";
        case Kind::OPTIONAL:
            return (type_params.empty() ? std::string("?") : type_params[0]->toString()) + "?";
        case Kind::LIST: {
            std::string result = "list";
            if (!type_params.empty()) {
                result += "<" + type_params[0]->toString() + ">";
            }
            return result;
        }
        case Kind::DICT: {
            std::string result = "dict";
            if (type_params.size() >= 2) {
                result += "<" + type_params[0]->toString() + ", " + 
                          type_params[1]->toString() + ">";
            }
            return result;
        }
        case Kind::PAIR: {
            std::string result = "pair";
            if (type_params.size() >= 2) {
                result += "<" + type_params[0]->toString() + ", " +
                          type_params[1]->toString() + ">";
            }
            return result;
        }
        case Kind::CUSTOM: {   // class, struct...; N5: struct genérico, Par[i32, string]
            if (type_params.empty()) return name;
            std::string result = name + "[";
            for (size_t i = 0; i < type_params.size(); ++i)
                result += (i ? ", " : "") + type_params[i]->toString();
            return result + "]";
        }
        default: return "unknown";
    }
}

bool Type::isNumeric() const {
    return kind == Kind::I32 || kind == Kind::I64 || kind == Kind::F32 || kind == Kind::F64;
}

bool Type::isComparable() const {
    return isNumeric() || kind == Kind::STRING || kind == Kind::BOOL;
}

// ============================================================================
// EXPRESSION IMPLEMENTATIONS
// ============================================================================

// r: TypeLiteral(list<i64>)
std::string TypeLiteralExpr::toString(int indent_level) const {
    (void)indent_level;
    return "TypeLiteral(" + type->toString() + ")";
}

// r: Literal("valor"), Literal(1), Literal(true), Literal(3.14)
std::string NullExpr::toString(int indent_level) const {
    return indent(indent_level) + "Null";
}

ElseExpr::~ElseExpr() = default;

std::string ElseExpr::toString(int indent_level) const {
    return indent(indent_level) + "Else(\n" + value->toString(indent_level + 1) + ",\n" +
           (block ? block->toString(indent_level + 1) : alternative->toString(indent_level + 1)) + ")";
}

std::string TernaryExpr::toString(int indent_level) const {
    return indent(indent_level) + "Ternary(\n" + condition->toString(indent_level + 1) + ",\n" +
           if_true->toString(indent_level + 1) + ",\n" + if_false->toString(indent_level + 1) + ")";
}

std::string YieldStmt::toString(int indent_level) const {
    return indent(indent_level) + "Yield(\n" + value->toString(indent_level + 1) + ")";
}

void filhosDe(const Expr& e, const std::function<void(const Expr&)>& f) {
    auto um = [&](const ExprPtr& x) { if (x) f(*x); };
    switch (e.node_kind) {
        case NodeKind::Binary: {
            auto& b = static_cast<const BinaryExpr&>(e);
            um(b.left); um(b.right);
            break;
        }
        case NodeKind::Unary: um(static_cast<const UnaryExpr&>(e).operand); break;
        case NodeKind::Call: {
            auto& c = static_cast<const CallExpr&>(e);
            for (const auto& a : c.arguments) um(a);
            for (const auto& p : c.interp) um(p.expr);
            break;
        }
        case NodeKind::MethodCall: {
            auto& m = static_cast<const MethodCallExpr&>(e);
            um(m.object);
            for (const auto& a : m.arguments) um(a);
            break;
        }
        case NodeKind::MemberAccess: um(static_cast<const MemberAccessExpr&>(e).object); break;
        case NodeKind::IndexAccess: {
            auto& i = static_cast<const IndexAccessExpr&>(e);
            um(i.object); um(i.index);
            break;
        }
        case NodeKind::Slice: {
            auto& s = static_cast<const SliceExpr&>(e);
            um(s.object); um(s.start); um(s.end); um(s.step);
            break;
        }
        case NodeKind::New:
            for (const auto& a : static_cast<const NewExpr&>(e).arguments) um(a);
            break;
        case NodeKind::Cast: um(static_cast<const CastExpr&>(e).operand); break;
        case NodeKind::ListLiteral:
            for (const auto& x : static_cast<const ListLiteralExpr&>(e).elements) um(x);
            break;
        case NodeKind::DictLiteral:
            for (const auto& [k, v] : static_cast<const DictLiteralExpr&>(e).pairs) { um(k); um(v); }
            break;
        case NodeKind::PairLiteral: {
            auto& p = static_cast<const PairLiteralExpr&>(e);
            um(p.first); um(p.second);
            break;
        }
        case NodeKind::Else: {
            auto& el = static_cast<const ElseExpr&>(e);
            um(el.value); um(el.alternative);
            break;
        }
        case NodeKind::Ternary: {
            auto& t = static_cast<const TernaryExpr&>(e);
            um(t.condition); um(t.if_true); um(t.if_false);
            break;
        }
        default: break;
    }
}

void expressoesDe(const Stmt& s, const std::function<void(const Expr&)>& f) {
    auto um = [&](const ExprPtr& x) { if (x) f(*x); };
    switch (s.node_kind) {
        case NodeKind::VarDecl:  um(static_cast<const VarDeclStmt&>(s).initializer); break;
        case NodeKind::Assign: {
            auto& a = static_cast<const AssignStmt&>(s);
            um(a.target); um(a.value);
            break;
        }
        case NodeKind::ExprStmt: um(static_cast<const ExprStmt&>(s).expression); break;
        case NodeKind::If:       um(static_cast<const IfStmt&>(s).condition); break;
        case NodeKind::While:    um(static_cast<const WhileStmt&>(s).condition); break;
        case NodeKind::For:      um(static_cast<const ForStmt&>(s).iterable); break;
        case NodeKind::Return:   um(static_cast<const ReturnStmt&>(s).value); break;
        case NodeKind::Throw:    um(static_cast<const ThrowStmt&>(s).value); break;
        case NodeKind::Yield:    um(static_cast<const YieldStmt&>(s).value); break;
        default: break;
    }
}

void instrucoesDe(const Stmt& s, const std::function<void(const Stmt&)>& f) {
    auto um = [&](const StmtPtr& x) { if (x) f(*x); };
    switch (s.node_kind) {
        case NodeKind::Block:
            for (const auto& x : static_cast<const BlockStmt&>(s).statements) um(x);
            break;
        case NodeKind::If: {
            auto& i = static_cast<const IfStmt&>(s);
            um(i.then_branch); um(i.else_branch);
            break;
        }
        case NodeKind::While: um(static_cast<const WhileStmt&>(s).body); break;
        case NodeKind::For:   um(static_cast<const ForStmt&>(s).body); break;
        case NodeKind::Try: {
            auto& t = static_cast<const TryStmt&>(s);
            um(t.body);
            for (const auto& h : t.handlers) um(h.body);
            um(t.finally_block);
            break;
        }
        default: break;
    }
}

void blocosDeElse(const Expr& e, const std::function<void(const BlockStmt&)>& f) {
    if (e.node_kind == NodeKind::Else) {
        auto& el = static_cast<const ElseExpr&>(e);
        if (el.block) f(static_cast<const BlockStmt&>(*el.block));
    }
    filhosDe(e, [&](const Expr& x) { blocosDeElse(x, f); });
}

std::string LiteralExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "Literal(";
    
    if (std::holds_alternative<std::int64_t>(value)) {
        oss << std::get<std::int64_t>(value);
    } else if (std::holds_alternative<double>(value)) {
        oss << std::get<double>(value);
    } else if (std::holds_alternative<std::string>(value)) {
        oss << "\"" << std::get<std::string>(value) << "\"";
    } else if (std::holds_alternative<bool>(value)) {
        oss << (std::get<bool>(value) ? "true" : "false");
    }
    
    oss << ")";
    return oss.str();
}

// r: Identifier(variavel_name), Identifier(function_name), Identifier(class_name)
std::string IdentifierExpr::toString(int indent_level) const {
    return indent(indent_level) + "Identifier(" + name + ")";
}

// r: BinaryExpr(op: "+", left: 2, right: 2), BinaryExpr(op: "==", left: "joca", right: "joka")
std::string BinaryExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "BinaryExpr(\n";
    oss << indent(indent_level + 1) << "op: " << tokenTypeToOperatorString(op) << "\n";
    oss << indent(indent_level + 1) << "left:\n" << left->toString(indent_level + 2) << "\n";
    oss << indent(indent_level + 1) << "right:\n" << right->toString(indent_level + 2) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: UnaryExpr(op: -, operand: 3), UnaryExpr(op: !, operand: variavel)
std::string UnaryExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "UnaryExpr(\n";
    oss << indent(indent_level + 1) << "op: " << tokenTypeToOperatorString(op) << "\n";
    oss << indent(indent_level + 1) << "operand:\n" << operand->toString(indent_level + 2) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: CallExpr(function: somar, [2, 3]), CallExpr(function: somar, [val1, val2])
std::string CallExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "CallExpr(\n";
    oss << indent(indent_level + 1) << "function: " << function_name << "\n";
    if (!type_args.empty()) {
        oss << indent(indent_level + 1) << "type_args: [";
        for (size_t i = 0; i < type_args.size(); ++i)
            oss << (i ? ", " : "") << type_args[i]->toString();
        oss << "]\n";
    }
    oss << indent(indent_level + 1) << "arguments: [\n";
    for (const auto& arg : arguments) {
        oss << arg->toString(indent_level + 2) << "\n";
    }
    oss << indent(indent_level + 1) << "]\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: MemberAccess(object: Identifier(lista), member: len), MemberAccess(object: Identifier(lista), member: add)
std::string MemberAccessExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "MemberAccess(\n";
    oss << indent(indent_level + 1) << "object:\n" << object->toString(indent_level + 2) << "\n";
    oss << indent(indent_level + 1) << "member: " << member_name << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: ListLiteral(Literal(1), Literal(2), Literal(3))
std::string ListLiteralExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "ListLiteral([\n";
    for (const auto& elem : elements) {
        oss << elem->toString(indent_level + 1) << "\n";
    }
    oss << indent(indent_level) << "])";
    return oss.str();
}

// r: DictLiteral({key: Literal("maçãs"), value: Literal(2)})
std::string DictLiteralExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "DictLiteral({\n";
    for (const auto& [key, value] : pairs) {
        oss << indent(indent_level + 1) << "[key:\n" << key->toString(indent_level + 2) << "\n";
        oss << indent(indent_level + 1) << "value:\n" << value->toString(indent_level + 2) << "]\n";
    }
    oss << indent(indent_level) << "})";
    return oss.str();
}

// r: PairLiteral(first: Literal("chave"), second: Literal(3.14))
std::string PairLiteralExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "PairLiteral(\n";
    oss << indent(indent_level + 1) << "first:\n"  << first->toString(indent_level + 2)  << "\n";
    oss << indent(indent_level + 1) << "second:\n" << second->toString(indent_level + 2) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: IndexAccess(object: Identifier(nomes), index: Literal(0))
//    IndexAccess(object: Identifier(casas), index: Literal("casa1"))
std::string IndexAccessExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "IndexAccess(\n";
    oss << indent(indent_level + 1) << "object:\n"  << object->toString(indent_level + 2) << "\n";
    oss << indent(indent_level + 1) << "index:\n"   << index->toString(indent_level + 2)  << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: Slice(object, start, end, step) — partes omitidas aparecem como "-"
std::string SliceExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "Slice(\n";
    oss << indent(indent_level + 1) << "object:\n" << object->toString(indent_level + 2) << "\n";
    const std::pair<const char*, const ExprPtr*> partes[] = {{"start", &start}, {"end", &end}, {"step", &step}};
    for (const auto& [nome, p] : partes) {
        oss << indent(indent_level + 1) << nome << ":";
        if (*p) oss << "\n" << (*p)->toString(indent_level + 2) << "\n";
        else    oss << " -\n";
    }
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: MethodCall(object: Identifier(Obejto), method: add, args: [Literal("Fernanda")])
std::string MethodCallExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "MethodCall(\n";
    oss << indent(indent_level + 1) << "object:\n" << object->toString(indent_level + 2) << "\n";
    oss << indent(indent_level + 1) << "method: " << method_name << "\n";
    oss << indent(indent_level + 1) << "arguments: [\n";
    for (const auto& arg : arguments) {
        oss << arg->toString(indent_level + 2) << "\n";
    }
    oss << indent(indent_level + 1) << "]\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// ============================================================================
// STATEMENT IMPLEMENTATIONS
// ============================================================================

// r: VarDecl(type: string, name: ola, initializer: Literal("Ola mundo!")), VarDecl(type: i64, name: num)
std::string VarDeclStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "VarDecl(\n";
    oss << indent(indent_level + 1) << "type: " << type->toString() << "\n";
    oss << indent(indent_level + 1) << "name: " << name << "\n";
    oss << indent(indent_level + 1) << "initializer:\n";
    if (initializer) {
        oss << initializer->toString(indent_level + 2) << "\n";
    } else {
        oss << indent(indent_level + 2) << "UNBOUND\n";    // nullptr
    }
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: Assign(op: =, target: Identifier(num), value: Literal(11))
std::string AssignStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "Assign(\n";
    oss << indent(indent_level + 1) << "op: " << tokenTypeToOperatorString(op) << "\n";
    oss << indent(indent_level + 1) << "target:\n" << target->toString(indent_level + 2) << "\n";
    oss << indent(indent_level + 1) << "value:\n" << value->toString(indent_level + 2) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r:  ExprStmt(CallExpr(function: somar, arguments: [ Literal(3), Literal(4.4) ]))
std::string ExprStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "ExprStmt(\n";
    oss << expression->toString(indent_level + 1) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: Block{ ... }
std::string BlockStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "Block {\n";
    for (const auto& stmt : statements) {
        oss << stmt->toString(indent_level + 1) << "\n";
    }
    oss << indent(indent_level) << "}";
    return oss.str();
}

// r: IfStmt(condition: Expr, then: Block {...}, else: Block {...})
std::string IfStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "IfStmt(\n";
    oss << indent(indent_level + 1) << "condition:\n" << condition->toString(indent_level + 2) << "\n";
    oss << indent(indent_level + 1) << "then:\n" << then_branch->toString(indent_level + 2) << "\n";
    if (else_branch) {
        oss << indent(indent_level + 1) << "else:\n" << else_branch->toString(indent_level + 2) << "\n";
    }
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: WhileStmt(conditon: Expr, body: Block {...})
std::string WhileStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "WhileStmt(\n";
    oss << indent(indent_level + 1) << "condition:\n" << condition->toString(indent_level + 2) << "\n";
    oss << indent(indent_level + 1) << "body:\n" << body->toString(indent_level + 2) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: ForStmt(type: i64, iterator: ovo, iterable: cartela, body: Block {...})
std::string ForStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "ForStmt(\n";
    oss << indent(indent_level + 1) << "type: " << type_iterator->toString() << "\n";
    oss << indent(indent_level + 1) << "iterator: " << iterator_name << "\n";
    oss << indent(indent_level + 1) << "iterable:\n" << iterable->toString(indent_level + 2) << "\n";
    oss << indent(indent_level + 1) << "body:\n" << body->toString(indent_level + 2) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: ReturnStmt(Literal(...))
std::string ReturnStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "ReturnStmt(";
    if (value) {
        oss << "\n" << value->toString(indent_level + 1) << "\n" << indent(indent_level);
    }
    oss << ")";
    return oss.str();
}

// r: FunctionDecl(name: fname, parameters: [i64 a, i64 b], return_type: i64, body: Block {...})
std::string FunctionDecl::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "FunctionDecl(\n";
    oss << indent(indent_level + 1) << "name: " << name << "\n";
    if (!type_params.empty()) {
        oss << indent(indent_level + 1) << "type_params: [";
        for (size_t i = 0; i < type_params.size(); ++i)
            oss << (i ? ", " : "") << type_params[i].lexeme;
        oss << "]\n";
    }
    oss << indent(indent_level + 1) << "parameters: [\n";
    for (const auto& param : parameters) {
        oss << indent(indent_level + 2) << param.type->toString() << " " << param.name << "\n";
    }
    oss << indent(indent_level + 1) << "]\n";
    oss << indent(indent_level + 1) << "return_type: " << return_type->toString() << "\n";
    oss << indent(indent_level + 1) << "body:\n" << body->toString(indent_level + 2) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: NewExpr(class: Pessoa, args: [Literal("Jose"), Literal(22), Literal(3.4)])
std::string NewExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "NewExpr(\n";
    oss << indent(indent_level + 1) << "class: " << class_name << "\n";
    oss << indent(indent_level + 1) << "arguments: [\n";
    for (size_t i = 0; i < arguments.size(); ++i) {
        // N5: criação pelo nome, campo: valor
        if (i < arg_names.size() && !arg_names[i].empty())
            oss << indent(indent_level + 2) << arg_names[i] << ":\n";
        oss << arguments[i]->toString(indent_level + 2) << "\n";
    }
    oss << indent(indent_level + 1) << "]\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: CastExpr(to: f64, Literal(5))
std::string CastExpr::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "CastExpr(\n";
    oss << indent(indent_level + 1) << "to: " << (resolved_type ? resolved_type->str() : "?") << "\n";
    oss << operand->toString(indent_level + 1) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// r: ClassDecl(name: Pilha, fields: [...], constructor: ..., priv_methods: [...], pub_methods: [...])
std::string ClassDecl::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "ClassDecl(\n";
    oss << indent(indent_level + 1) << "name: " << class_name << "\n";

    // Campos privados
    oss << indent(indent_level + 1) << "fields: [\n";
    for (const auto& f : fields) {
        oss << indent(indent_level + 2) << f.type->toString() << " " << f.name;
        if (f.initializer) {
            oss << " =\n" << f.initializer->toString(indent_level + 3) << "\n";
        } else {
            oss << " (UNBOUND)\n";
        }
    }
    oss << indent(indent_level + 1) << "]\n";

    // Construtor (opcional)
    if (constructor) {
        oss << indent(indent_level + 1) << "constructor: " << class_name << "(\n";
        for (const auto& p : constructor->parameters) {
            oss << indent(indent_level + 2) << p.type->toString() << " " << p.name << "\n";
        }
        oss << indent(indent_level + 1) << ")\n";
        oss << indent(indent_level + 1) << "constructor_body:\n";
        oss << constructor->body->toString(indent_level + 2) << "\n";
    } else {
        oss << indent(indent_level + 1) << "constructor: false\n";
    }

    // Métodos privados — fora do pub{}
    if (!priv_methods.empty()) {
        oss << indent(indent_level + 1) << "priv_methods: [\n";
        for (const auto& m : priv_methods) {
            if (m) oss << m->toString(indent_level + 2) << "\n";
        }
        oss << indent(indent_level + 1) << "]\n";
    }

    // Métodos públicos — dentro do pub{}
    oss << indent(indent_level + 1) << "pub_methods: [\n";
    for (const auto& m : pub_methods) {
        if (m) oss << m->toString(indent_level + 2) << "\n";
    }
    oss << indent(indent_level + 1) << "]\n";

    oss << indent(indent_level) << ")";
    return oss.str();
}

// ============================================================================
// PROGRAM IMPLEMENTATION
// ============================================================================

// r: Program {...}
std::string Program::toString() const {
    std::ostringstream oss;
    oss << "Program {\n";
    for (const auto& stmt : statements) {
        oss << stmt->toString(1) << "\n\n";
    }
    oss << "}";
    return oss.str();
}

// ============================================================================
// UTILITIES
// ============================================================================

// basicamente retorna identações, meio que nada haver
std::string indent(int level) {
    return std::string(level * 2, ' ');
}

// verifica qual TokenType é, e retorna a string equivalente
std::string tokenTypeToOperatorString(TokenType type) {
    switch (type) {
        case TokenType::OP_PLUS: return "+";
        case TokenType::OP_MINUS: return "-";
        case TokenType::OP_MULTIPLY: return "*";
        case TokenType::OP_DIVIDE: return "/";
        case TokenType::OP_MODULO: return "%";
        case TokenType::OP_EQUAL: return "==";
        case TokenType::OP_NOT_EQUAL: return "!=";
        case TokenType::OP_LESS: return "<";
        case TokenType::OP_LESS_EQUAL: return "<=";
        case TokenType::OP_GREATER: return ">";
        case TokenType::OP_GREATER_EQUAL: return ">=";
        case TokenType::OP_AND: return "&&";
        case TokenType::OP_OR: return "||";
        case TokenType::OP_NOT: return "!";
        case TokenType::OP_ASSIGN: return "=";
        case TokenType::OP_PLUS_ASSIGN:     return "+=";
        case TokenType::OP_MINUS_ASSIGN:    return "-=";
        case TokenType::OP_MULTIPLY_ASSIGN: return "*=";
        case TokenType::OP_DIVIDE_ASSIGN:   return "/=";
        case TokenType::OP_MODULO_ASSIGN:   return "%=";
        default: return "<?>";
    }
}

} // namespace cinza

namespace cinza {

// C3: StructDecl(name: Ponto, fields: [...])
std::string StructDecl::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "StructDecl(\n";
    oss << indent(indent_level + 1) << "name: " << name << "\n";
    if (!type_params.empty()) {   // N5: struct genérico
        oss << indent(indent_level + 1) << "type_params: [";
        for (size_t i = 0; i < type_params.size(); ++i)
            oss << (i ? ", " : "") << type_params[i].lexeme;
        oss << "]\n";
    }
    oss << indent(indent_level + 1) << "fields: [\n";
    for (const auto& f : fields) {
        oss << indent(indent_level + 2) << f.type->toString() << " " << f.name;
        if (f.initializer) oss << " =\n" << f.initializer->toString(indent_level + 3);
        oss << "\n";
    }
    oss << indent(indent_level + 1) << "]\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

// C4
std::string TryStmt::toString(int indent_level) const {
    std::ostringstream oss;
    oss << indent(indent_level) << "TryStmt(\n" << body->toString(indent_level + 1) << "\n";
    for (const auto& h : handlers) {
        oss << indent(indent_level + 1) << "except (" << h.type_name << " " << h.var_name << "):\n"
            << h.body->toString(indent_level + 2) << "\n";
    }
    if (finally_block)
        oss << indent(indent_level + 1) << "finally:\n" << finally_block->toString(indent_level + 2) << "\n";
    oss << indent(indent_level) << ")";
    return oss.str();
}

std::string ThrowStmt::toString(int indent_level) const {
    return indent(indent_level) + "ThrowStmt(\n" + value->toString(indent_level + 1) + "\n" +
           indent(indent_level) + ")";
}

std::string InterfaceDecl::toString(int indent_level) const {
    std::string s = indent(indent_level) + "InterfaceDecl(" + name + ": ";
    for (size_t i = 0; i < methods.size(); ++i) s += (i ? ", " : "") + methods[i].name;
    return s + ")";
}

std::string EnumDecl::toString(int indent_level) const {
    std::string s = indent(indent_level) + "EnumDecl(" + name + ": ";
    for (size_t i = 0; i < members.size(); ++i) s += (i ? ", " : "") + members[i];
    return s + ")";
}

std::string ErrorDecl::toString(int indent_level) const {
    return indent(indent_level) + "ErrorDecl(" + name + ")";
}

// C2
std::string BreakStmt::toString(int indent_level) const {
    return indent(indent_level) + "BreakStmt()";
}

std::string ContinueStmt::toString(int indent_level) const {
    return indent(indent_level) + "ContinueStmt()";
}

// C1: += → +, -= → -, *= → *, /= → /, %= → %
TokenType compoundBaseOp(TokenType op) {
    switch (op) {
        case TokenType::OP_PLUS_ASSIGN:     return TokenType::OP_PLUS;
        case TokenType::OP_MINUS_ASSIGN:    return TokenType::OP_MINUS;
        case TokenType::OP_MULTIPLY_ASSIGN: return TokenType::OP_MULTIPLY;
        case TokenType::OP_DIVIDE_ASSIGN:   return TokenType::OP_DIVIDE;
        case TokenType::OP_MODULO_ASSIGN:   return TokenType::OP_MODULO;
        default:                            return op;
    }
}

} // namespace cinza
