// Q15: as extensões em C++ na runtime (extensoes/DESENHO.md, seções 4 e 6): o carregador, o CzHost
// e a ponte das chamadas. Usado por cinzart.cpp (cz_nativa_resolve, cz_externa,
// cz_extensoes_confere).
#ifndef CINZA_EXTENSOES_H
#define CINZA_EXTENSOES_H

#include "../value.h"
#include <span>

namespace cinza {

// Na partida, para cada extern fn do programa ("@ext:<biblioteca>\t<prefixo>", a assinatura) e
// cada error declarado num contrato ("@exterro:<biblioteca>", o nome completo): carrega a
// biblioteca (uma vez) e confere a assinatura. Os problemas ficam anotados para o
// extensoesConfere; devolve o que o cz_externa recebe depois.
const void* extensaoResolve(const char* modulo, const char* nome);

// Depois de todos os resolve: o que a extensão registra e o contrato não declara, e os problemas
// anotados. Com algum, mostra todos e termina o programa (código 1), antes da main.
void extensoesConfere();

// Uma chamada: os argumentos convertidos para a ABI, a função da extensão, o resultado de volta.
// Uma falha lança RuntimeError (um error declarado, ou ExtensionError), sem posição.
Value extensaoChama(const void* fn, std::span<const Value> args);

}  // namespace cinza

#endif
