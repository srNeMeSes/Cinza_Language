#ifndef CINZA_EXTENSAO_CMD_H
#define CINZA_EXTENSAO_CMD_H

#include <string>
#include <vector>

namespace cinza {

// Q15, fase 4 (extensoes/DESENHO.md): os comandos das extensões em C++.
//   cinza ext init <nome> [pasta]   um projeto de extensão pronto para compilar: o czm.mod com
//                                   `nativo <nome>`, o contrato <nome>.cinza, o C++ em cpp/ (pelo
//                                   SDK, cinza/extensao.hpp) e um teste.cinza
//   cinza ext build                 compila o cpp/ do projeto (a pasta do czm.mod) em
//                                   nativo/<nome>.dll ou .so, com o compilador de C++ do sistema
//                                   (CINZA_CXX, ou c++, g++, clang++) e o SDK desta instalação; sem
//                                   os símbolos (-s), a menos que se peça --depuracao (-g)
//   cinza ext build --empacotar <versão>
//                                   e depois empacota a pasta nativo/ (a extensão inteira: a
//                                   biblioteca e o que ela traz) em dist/<nome>-<versão>-
//                                   <plataforma>.tar.gz, conferido como o cinza get o confere e
//                                   carregado num processo à parte (revisão bruta, item 9)
int comandoExt(const std::vector<std::string>& args);

// Compila o cpp/ de um projeto de extensão (a pasta do czm.mod) na biblioteca `saida`, com o
// compilador de C++ do sistema e o SDK desta instalação (o ext build e o cinza get, fase 5). Sem
// `depuracao`, a biblioteca sai sem os símbolos (-s); com ela, com a informação de depuração (-g)
bool compilaExtensao(const std::string& raiz_projeto, const std::string& nome, const std::string& saida,
                     std::string& erro, bool depuracao = false);
std::string plataformaAtual();         // "windows-x64" ou "linux-x64"
std::string extensaoDaPlataforma();    // ".dll" ou ".so"

}  // namespace cinza

#endif
