#ifndef CINZA_TYPES_H
#define CINZA_TYPES_H

#include "source_files.h"   // nomeDeTipo (decisão 7)
#include <algorithm>
#include <map>
#include <set>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

namespace cinza {

// ============================================================================
// TIPOS COMO ESTRUTURA (B1)
//
// Antes, o semântico representava tipos como strings ("dict<string, i64>") e
// os desmontava com extractTypeParams/substr/trim. Agora cada tipo é um
// TypeInfo imutável, criado uma única vez pelo TypeContext (hash-consing):
//
//   - igualdade de tipos = comparação de ponteiros (TypeRef)
//   - parâmetros acessados direto em `params`, sem parsing de texto
//   - `str()` devolve a forma canônica, usada só em mensagens de erro
//
// Tempo de vida: os TypeInfo vivem até o fim do processo (o compilador lê
// resolved_type de CastExpr depois que o semântico terminou).
// ============================================================================

struct TypeInfo;
using TypeRef = const TypeInfo*;

struct TypeInfo {
    enum class Kind { I64, F64, I32, F32, String, Bool, Void, Var, List, Dict, Pair, Class, Struct, Error,
                      TypeVar /* C6: só em assinaturas nativas */,
                      Type    /* valor devolvido por type() e escrito como int, list<int>, Pessoa */,
                      Enum    /* enum Cor { ... }: só nomes, sem int por trás */,
                      Interface /* interface Forma { ... }: aceita objeto de classe que a cumpre */,
                      Optional  /* T? (Q1b): params {T}; admite null */,
                      Null      /* o tipo do literal null: só cabe num T? */ };

    Kind                 kind;
    std::vector<TypeRef> params;   // List: {T}; Dict: {K, V}; Pair: {A, B}
    std::string          name;     // Class/Struct/Error/Enum: nome do tipo (vazio nos demais)
    std::string          text;     // forma canônica: "i64", "dict<string, i64>", "Pessoa"

    const std::string& str() const { return text; }

    bool is(Kind k)       const { return kind == k; }
    // Seção K: duas famílias numéricas que não se misturam
    bool isInteger()      const { return kind == Kind::I32 || kind == Kind::I64; }
    bool isFloat()        const { return kind == Kind::F32 || kind == Kind::F64; }
    bool isNumeric()      const { return isInteger() || isFloat(); }
    bool isPrimitive()    const { return isNumeric() || kind == Kind::String || kind == Kind::Bool; }
    bool isGeneric()      const { return kind == Kind::List || kind == Kind::Dict || kind == Kind::Pair; }

    // Parâmetros com nome (só válidos no kind correspondente)
    TypeRef elem()  const { return params[0]; }   // list<T>; T? (o T)
    TypeRef key()   const { return params[0]; }   // dict<K, V>
    TypeRef value() const { return params[1]; }   // dict<K, V>
    TypeRef first() const { return params[0]; }   // pair<A, B>
    TypeRef second()const { return params[1]; }   // pair<A, B>

};

// Fábrica única de tipos. Todo TypeRef vem daqui, então dois tipos iguais
// são sempre o mesmo ponteiro.
class TypeContext {
public:
    using Kind = TypeInfo::Kind;

    static TypeContext& instance() {
        static TypeContext ctx;
        return ctx;
    }

    // Q11: os primitivos são guardados na primeira vez — o runtime os pede no caminho quente
    // (conversões, funções da biblioteca), e cada intern é uma busca no mapa com chave composta
    TypeRef i64Type()     { return primitivo(p_i64, Kind::I64); }
    TypeRef f64Type()     { return primitivo(p_f64, Kind::F64); }
    TypeRef i32Type()     { return primitivo(p_i32, Kind::I32); }
    TypeRef f32Type()     { return primitivo(p_f32, Kind::F32); }
    TypeRef stringType()  { return primitivo(p_string, Kind::String); }
    TypeRef boolType()    { return primitivo(p_bool, Kind::Bool); }
    TypeRef voidType()    { return primitivo(p_void, Kind::Void); }
    TypeRef varType()     { return primitivo(p_var, Kind::Var); }

    TypeRef list(TypeRef elem)              { return intern(Kind::List, {elem}, ""); }
    TypeRef dict(TypeRef key, TypeRef val)  { return intern(Kind::Dict, {key, val}, ""); }
    TypeRef pair(TypeRef a, TypeRef b)      { return intern(Kind::Pair, {a, b}, ""); }
    TypeRef optional(TypeRef t)             { return intern(Kind::Optional, {t}, ""); }
    TypeRef nullType()                      { return primitivo(p_null, Kind::Null); }
    TypeRef classType(const std::string& n) { return intern(Kind::Class, {}, n); }
    TypeRef structType(const std::string& n){ return intern(Kind::Struct, {}, n); }
    // C4: tipo de erro ("Error" é a raiz; ValueError, SaldoInsuficiente...)
    TypeRef errorType(const std::string& n) { return intern(Kind::Error, {}, n); }
    // C6: variável de tipo de assinatura nativa ("T"); "any" aceita qualquer tipo
    TypeRef typeVar(const std::string& n)   { return intern(Kind::TypeVar, {}, n); }
    // tipo dos valores de type() e dos literais de tipo
    TypeRef typeType() { return primitivo(p_type, Kind::Type); }
    TypeRef enumType(const std::string& n) { return intern(Kind::Enum, {}, n); }
    TypeRef interfaceType(const std::string& n) { return intern(Kind::Interface, {}, n); }
    void    declareInterface(const std::string& n) { interface_names.insert(n); }
    // class X : Forma — a relação declarada (conferida no semântico)
    void    declareImplements(const std::string& cls, const std::string& iface) {
        implementa.insert({cls, iface});
    }
    bool    implements(const std::string& cls, const std::string& iface) const {
        return implementa.count({cls, iface}) > 0;
    }
    void    declareEnum(const std::string& n)  { enum_names.insert(n); }
    void    declareError(const std::string& n)       { error_names.insert(n); }
    bool    isError(const std::string& n)      const { return error_names.count(n) > 0; }

    // C3: um nome de tipo escrito no código (Type::CUSTOM) pode ser class ou
    // struct. Os structs são declarados antes de qualquer conversão de tipo.
    void    declareStruct(const std::string& n) { struct_names.insert(n); }
    TypeRef named(const std::string& n) {
        if (struct_names.count(n)) return structType(n);
        if (error_names.count(n))  return errorType(n);   // C4
        if (enum_names.count(n))   return enumType(n);
        if (interface_names.count(n)) return interfaceType(n);
        return classType(n);
    }

private:
    using Key = std::tuple<Kind, std::vector<TypeRef>, std::string>;
    std::map<Key, std::unique_ptr<TypeInfo>> table;
    std::set<std::string>                    struct_names;   // C3
    std::set<std::string>                    error_names;    // C4
    std::set<std::string>                    enum_names;
    std::set<std::string>                    interface_names;
    std::set<std::pair<std::string, std::string>> implementa;   // (classe, interface)

    TypeRef p_i64 = nullptr, p_f64 = nullptr, p_i32 = nullptr, p_f32 = nullptr, p_string = nullptr,
            p_bool = nullptr, p_void = nullptr, p_var = nullptr, p_null = nullptr, p_type = nullptr;
    TypeRef primitivo(TypeRef& guardado, Kind k) { return guardado ? guardado : (guardado = intern(k, {}, "")); }

    TypeContext() = default;
    TypeContext(const TypeContext&)            = delete;
    TypeContext& operator=(const TypeContext&) = delete;

    TypeRef intern(Kind kind, std::vector<TypeRef> params, const std::string& name) {
        Key key{kind, params, name};
        auto it = table.find(key);
        if (it != table.end()) return it->second.get();

        auto info    = std::make_unique<TypeInfo>();
        info->kind   = kind;
        info->params = std::move(params);
        info->name   = name;
        info->text   = canonical(*info);
        TypeRef ref  = info.get();
        table.emplace(std::move(key), std::move(info));
        return ref;
    }

    // Mesmo formato de Type::toString() (ast.cpp), para as mensagens não mudarem
    static std::string canonical(const TypeInfo& t) {
        switch (t.kind) {
            case Kind::I64:     return "i64";
            case Kind::F64:     return "f64";
            case Kind::I32:     return "i32";
            case Kind::F32:     return "f32";
            case Kind::String:  return "string";
            case Kind::Bool:    return "bool";
            case Kind::Void:    return "void";
            case Kind::Var:     return "var";
            case Kind::List:    return "list<" + t.params[0]->text + ">";
            case Kind::Dict:    return "dict<" + t.params[0]->text + ", " + t.params[1]->text + ">";
            case Kind::Pair:    return "pair<" + t.params[0]->text + ", " + t.params[1]->text + ">";
            // revisão bruta, decisão 7: o tipo de um módulo sai qualificado (m.Segredo) — nas
            // mensagens, no type() e no print
            case Kind::Class:   return nomeDeTipo(t.name);
            case Kind::Struct:  return nomeDeTipo(t.name);
            case Kind::Error:   return nomeDeTipo(t.name);
            case Kind::TypeVar: return t.name;
            case Kind::Type:    return "type";
            case Kind::Enum:    return nomeDeTipo(t.name);
            case Kind::Interface: return nomeDeTipo(t.name);
            case Kind::Optional: return t.params[0]->text + "?";
            case Kind::Null:     return "null";
        }
        return "unknown";
    }
};

} // namespace cinza

#endif // CINZA_TYPES_H
