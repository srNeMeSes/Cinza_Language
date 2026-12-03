#ifndef CINZA_RODAR_H
#define CINZA_RODAR_H

#include <string>
#include <vector>

namespace cinza {

// Q13: o backend único. `cinza prog.cinza args...` compila o programa pelo cinzac (o compilador
// nativo, ao lado do cinza) num cache e roda o executável com os argumentos, a entrada e a saída
// do próprio cinza; devolve o código de saída dele (ou 1, com um erro de compilação já mostrado
// pelo cinzac). O cache (CINZA_CACHE, ou ~/.cinza/cache) guarda cada executável com o manifesto
// dos arquivos que a compilação leu: sem mudança neles, o programa roda sem compilar de novo.
int rodaPrograma(const std::string& arquivo, const std::vector<std::string>& args);

}  // namespace cinza

#endif
