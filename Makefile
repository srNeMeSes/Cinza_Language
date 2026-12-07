# Makefile para o Compilador da Linguagem Cinza
# C++20, otimização -O3, warnings habilitados
# No PowerShell (MinGW) o comando é `mingw32-make`; no MSYS2 e no Linux é `make`.
# `make debug` (ASan/UBSan) no Windows só funciona pelo MSYS2 CLANG64.
# O compilador precisa de C++20 e do #embed (biblioteca.cpp): GCC 15 ou Clang 19 em diante
# (no Linux, `make CXX=clang++-20` troca o compilador).

CXX = g++
CXXFLAGS = -std=c++20 -O3 -Wall -Wextra -pedantic
DEPFLAGS = -MMD -MP
TARGET = cinza
SOURCES = main.cpp lexer.cpp parser.cpp ast.cpp semantic.cpp operacoes.cpp natives.cpp stdlib.cpp regex.cpp plataforma.cpp module_loader.cpp pacotes.cpp biblioteca.cpp formatador.cpp lsp/servidor.cpp lsp/indice.cpp \
          rodar.cpp extensao_cmd.cpp
OBJECTS = $(SOURCES:.cpp=.o)
DEPS = $(OBJECTS:.o=.d)

# No MSYS2 CLANG64 não existe g++, só clang++ (é o ambiente com ASan no Windows)
ifeq ($(MSYSTEM),CLANG64)
    CXX = clang++
endif

# O binário ganha .exe em qualquer Windows (PowerShell, MSYS2).
# A6: pilha nativa de 64 MB (a padrão do Windows tem 1 MB), com folga para a
# recursão do compilador e do semântico em programas muito aninhados.
ifneq ($(OS)$(MSYSTEM),)
    EXE = .exe
    # Q5: estático, para rodar fora do ambiente de compilação (sem as DLLs do GCC)
    LDFLAGS = -static -Wl,--stack,67108864
else
    EXE =
    LDFLAGS =
endif

# Diferenças de shell: sem sh no PATH (PowerShell/cmd) o make fica com o
# valor padrão "sh.exe" e roda as receitas no cmd.exe
ifeq ($(SHELL),sh.exe)
    RM = del /Q /F
    COPY = copy /Y
    mkdirp = if not exist $(subst /,\,$1) mkdir $(subst /,\,$1)
    rmrf = if exist $(subst /,\,$1) rmdir /S /Q $(subst /,\,$1)
    PYTHON ?= python
    # o del do cmd entende '/' como opção: caminhos precisam de '\'
    fixpath = $(subst /,\,$1)
    # O cmd não interpreta códigos ANSI
    RED =
    GREEN =
    YELLOW =
    NC =
else
    RM = rm -f
    COPY = cp
    mkdirp = mkdir -p $1
    rmrf = rm -rf $1
    PYTHON ?= python3
    fixpath = $1
    RED = \033[0;31m
    GREEN = \033[0;32m
    YELLOW = \033[1;33m
    NC = \033[0m
endif

TARGET_BIN = $(TARGET)$(EXE)
UNIT_BIN   = tests/unit_value$(EXE)
UNIT_TYPES = tests/unit_types$(EXE)
UNIT_GC    = tests/unit_gc$(EXE)

# Regra principal
all: $(TARGET_BIN)
	@echo "$(GREEN)✓ Compilação concluída com sucesso!$(NC)"
	@echo "$(YELLOW)Execute: ./$(TARGET_BIN) program.cinza$(NC)"

# Linkagem
$(TARGET_BIN): $(OBJECTS)
	@echo "$(YELLOW)Linkando...$(NC)"
	$(CXX) $(CXXFLAGS) -o $(TARGET_BIN) $(OBJECTS) $(LDFLAGS)

# Compilação dos arquivos objeto (dependências de headers via -MMD -MP)
%.o: %.cpp
	@echo "$(YELLOW)Compilando $<...$(NC)"
	$(CXX) $(CXXFLAGS) $(DEPFLAGS) -c $< -o $@

-include $(DEPS)

# Build de depuração com sanitizers
debug: CXXFLAGS = -std=c++20 -O0 -g -Wall -Wextra -fsanitize=address,undefined -DCINZA_CONFERE_REFS
debug: LDFLAGS := $(filter-out -static,$(LDFLAGS))
debug: clean $(TARGET_BIN)

# Roda a suíte de testes em tests/ pelo cinza (Q13: o backend único — cada programa é compilado
# pelo cinzac, em -O0, e roda nativo; por isso o test pede o cinzac)
test: $(TARGET_BIN) cinzac $(UNIT_BIN) $(UNIT_TYPES) $(UNIT_GC)
	./$(UNIT_BIN)
	./$(UNIT_TYPES)
	./$(UNIT_GC)
	$(PYTHON) tests/run_tests.py $(TARGET_BIN)

# Testes de unidade em C++ (itens sem reprodução em .cinza, ex.: A11)
$(UNIT_BIN): tests/unit_value.cpp value.h ast.h lexer.h types.h gc_object.h
	$(CXX) $(CXXFLAGS) -o $(UNIT_BIN) tests/unit_value.cpp

$(UNIT_TYPES): tests/unit_types.cpp types.h
	$(CXX) $(CXXFLAGS) -o $(UNIT_TYPES) tests/unit_types.cpp

$(UNIT_GC): tests/unit_gc.cpp gc.h gc_object.h value.h
	$(CXX) $(CXXFLAGS) -o $(UNIT_GC) tests/unit_gc.cpp

# ---------------------------------------------------------------------------
# cinzac: o compilador nativo (llvm/DESENHO.md; seções P e Q5 do REVISAO_V2.md), pelo LLVM 20.
# Fica em llvm/bin/, com a pasta runtime/ ao lado: a libcinzart.a (o runtime que os programas
# gerados ligam) e, no Windows, as bibliotecas de partida e a do C++, para o cinzac ligar sozinho.
# - Windows (Q5): o cinzac é um executável só, sem DLLs. O LLVM e o lld vão estáticos (o lld liga
#   os programas dentro do cinzac, llvm/ligador.cpp), e por isso o cinzac e o runtime são
#   compilados pelo clang do MSYS2 CLANG64, com a libc++ das bibliotecas do LLVM (LLVM_PREFIX
#   troca a pasta), em objetos à parte dos do cinza (build/cinzac/). Do CLANG64 vêm também, para
#   runtime/, os arquivos de partida, a libc++ e as bibliotecas do mingw-w64.
# - Linux (Q4): o LLVM 20 do sistema, pelo llvm-config-20 ou llvm-config (LLVM_CONFIG troca), com
#   o compilador do projeto; os programas são ligados pelo g++. O llvm-config só roda quando o
#   cinzac é pedido: o `make` do cinza não precisa do LLVM.
ifneq ($(OS)$(MSYSTEM),)
    LLVM_PREFIX  ?= C:/msys64/clang64
    LLVM_CONFIG  ?= $(LLVM_PREFIX)/bin/llvm-config
    LLVM_INCLUDE  = $(LLVM_PREFIX)/include
    CINZAC_CXX   ?= $(LLVM_PREFIX)/bin/clang++
    CINZAC_AR    ?= $(LLVM_PREFIX)/bin/llvm-ar
    CINZAC_FLAGS  = -DCINZA_LLD
    # estático, sem os símbolos e sem as seções não usadas (de 134 MB para ~47 MB)
    CINZAC_STATIC = -static -Wl,--gc-sections -s
    # o lld embutido, sem o libxml2 (o manifesto do Windows, que o driver MinGW nunca junta) e só o
    # alvo x86 (os outros com inicializações vazias: o lld pede todos, por causa do LTO)
    CINZAC_LLD    = llvm/ligador.cpp llvm/xml_vazio.cpp llvm/alvos_vazios.cpp
    # o lld (MinGW e o COFF que ele usa) antes do LLVM, de que depende; do LLVM, só os componentes
    # que o cinzac e o lld usam; as bibliotecas do sistema do LLVM estático (o zstd estático, não o
    # da DLL; sem o libxml2) e o bcrypt da libc++
    LLVM_COMPS    = x86 passes lto libdriver windowsdriver windowsmanifest debuginfopdb option
    LLVM_LIBS     = -llldMinGW -llldCOFF -llldCommon $(shell $(LLVM_CONFIG) --link-static --libs $(LLVM_COMPS)) \
                    $(filter-out -lxml2,$(subst -lzstd.dll,-lzstd,$(shell $(LLVM_CONFIG) --link-static --system-libs))) \
                    -lbcrypt
    RUNTIME_LIBS  = crt2.o crtbegin.o crtend.o libc++.a libunwind.a libmingw32.a libmingwex.a libmoldname.a \
                    libmsvcrt.a libadvapi32.a libshell32.a libuser32.a libkernel32.a libwinpthread.a libbcrypt.a
    RUNTIME_RT    = $(LLVM_PREFIX)/lib/clang/20/lib/windows/libclang_rt.builtins-x86_64.a
else
    LLVM_CONFIG  ?= $(firstword $(shell command -v llvm-config-20 llvm-config 2>/dev/null) llvm-config)
    LLVM_INCLUDE  = $(shell $(LLVM_CONFIG) --includedir)
    CINZAC_CXX   ?= $(CXX)
    CINZAC_AR    ?= ar
    CINZAC_FLAGS  =
    CINZAC_STATIC =
    CINZAC_LLD    =
    LLVM_LIBS     = $(shell $(LLVM_CONFIG) --ldflags) $(shell $(LLVM_CONFIG) --libs) \
                    -Wl,-rpath,$(shell $(LLVM_CONFIG) --libdir)
    RUNTIME_LIBS  =
    RUNTIME_RT    =
    # Q5: a distribuição do Linux (make ESTATICO=1, no Alpine, com a musl): o cinza e o cinzac
    # estáticos, que rodam em qualquer Linux x86-64; o lld ELF dentro do cinzac, e em runtime/ a
    # musl e as bibliotecas do LLVM para o C++ (libc++, libc++abi, libunwind, compiler-rt: todas de
    # licença permissiva, como no Windows), para os programas gerados também saírem estáticos. O
    # runtime é compilado com a libc++; o cinzac, com a libstdc++ do LLVM do Alpine (o layout que
    # os dois compartilham é fixado por static_assert em cinzart.cpp e emissor.cpp).
    ifeq ($(ESTATICO),1)
        LDFLAGS       = -static -s
        RUNTIME_STDLIB = -stdlib=libc++
        CINZAC_FLAGS  = -DCINZA_LLD
        CINZAC_STATIC = -static -Wl,--gc-sections -s
        CINZAC_LLD    = llvm/ligador.cpp llvm/alvos_vazios.cpp
        LLVM_COMPS    = x86 passes lto option
        # LLD_LIBDIR: onde estão as bibliotecas estáticas do lld (o Alpine só traz as .so; o CI as
        # compila da fonte, com o mesmo LLVM)
        LLVM_LIBS     = $(addprefix -L,$(LLD_LIBDIR)) $(shell $(LLVM_CONFIG) --ldflags) -llldELF -llldCommon \
                        $(shell $(LLVM_CONFIG) --link-static --libs $(LLVM_COMPS)) \
                        $(filter-out -lxml2,$(shell $(LLVM_CONFIG) --link-static --system-libs))
        RUNTIME_LIBS  = crt1.o crti.o crtn.o libc.a libc++.a libc++abi.a libunwind.a
        RUNTIME_RT    = $(shell $(CINZAC_CXX) -print-resource-dir)/lib/linux/libclang_rt.builtins-x86_64.a
        RUNTIME_CRT   = $(shell $(CINZAC_CXX) -print-resource-dir)/lib/linux/clang_rt.crt
        RUNTIME_LIBS += crtbegin.o crtend.o
    endif
endif
LLVM_BIN    = llvm/bin
RUNTIME_DIR = $(LLVM_BIN)/runtime
CINZAC_BIN  = $(LLVM_BIN)/cinzac$(EXE)
LIBCINZART  = $(RUNTIME_DIR)/libcinzart.a
CZ_DIR      = build/cinzac
# o runtime em objetos à parte: no Linux estático ele usa a libc++ (RUNTIME_STDLIB), e o cinzac a
# libstdc++ do LLVM do sistema
RT_DIR      = build/runtime
CINZAC_SRC  = lexer.cpp parser.cpp ast.cpp semantic.cpp module_loader.cpp pacotes.cpp biblioteca.cpp operacoes.cpp \
              natives.cpp stdlib.cpp regex.cpp plataforma.cpp llvm/cir.cpp llvm/gera_cir.cpp llvm/emissor.cpp \
              llvm/cinzac.cpp extensao_cmd.cpp $(CINZAC_LLD)
RUNTIME_SRC = operacoes.cpp natives.cpp stdlib.cpp regex.cpp plataforma.cpp llvm/cinzart.cpp llvm/extensoes.cpp
CINZAC_OBJ  = $(addprefix $(CZ_DIR)/,$(CINZAC_SRC:.cpp=.o))
RUNTIME_OBJ = $(addprefix $(RT_DIR)/,$(RUNTIME_SRC:.cpp=.o))
RUNTIME_ARQ = $(addprefix $(RUNTIME_DIR)/,$(RUNTIME_LIBS) $(notdir $(RUNTIME_RT)))
-include $(CINZAC_OBJ:.o=.d) $(RUNTIME_OBJ:.o=.d)

cinzac: $(CINZAC_BIN) $(LIBCINZART) $(RUNTIME_ARQ)
	@echo "$(GREEN)✓ cinzac pronto em $(CINZAC_BIN)$(NC)"

# Q12: uma seção por função e por dado, para o --gc-sections do cinzac tirar do executável o que o
# programa não usa
RT_SECOES   = -ffunction-sections -fdata-sections
$(RT_DIR)/%.o: %.cpp
	@$(call mkdirp,$(patsubst %/,%,$(dir $@)))
	$(CINZAC_CXX) $(CXXFLAGS) $(RT_SECOES) $(RUNTIME_STDLIB) $(DEPFLAGS) -c $< -o $@

$(CZ_DIR)/%.o: %.cpp
	@$(call mkdirp,$(patsubst %/,%,$(dir $@)))
	$(CINZAC_CXX) $(CXXFLAGS) $(CINZAC_FLAGS) -idirafter $(LLVM_INCLUDE) $(DEPFLAGS) -c $< -o $@

$(CINZAC_BIN): $(CINZAC_OBJ)
	@$(call mkdirp,$(LLVM_BIN))
	$(CINZAC_CXX) $(CXXFLAGS) $(CINZAC_STATIC) -o $@ $(CINZAC_OBJ) $(LLVM_LIBS) $(LDFLAGS)

$(LIBCINZART): $(RUNTIME_OBJ)
	@$(call mkdirp,$(RUNTIME_DIR))
	$(CINZAC_AR) rcs $@ $(RUNTIME_OBJ)

ifneq ($(OS)$(MSYSTEM),)
$(RUNTIME_DIR)/%: $(LLVM_PREFIX)/lib/%
	@$(call mkdirp,$(RUNTIME_DIR))
	$(COPY) "$(call fixpath,$<)" "$(call fixpath,$@)"

$(RUNTIME_DIR)/$(notdir $(RUNTIME_RT)): $(RUNTIME_RT)
	@$(call mkdirp,$(RUNTIME_DIR))
	$(COPY) "$(call fixpath,$<)" "$(call fixpath,$@)"
else
# o crtbegin/crtend do compiler-rt (sem o GCC), com os nomes de sempre
$(RUNTIME_DIR)/crtbegin.o:
	@$(call mkdirp,$(RUNTIME_DIR))
	cp "$(RUNTIME_CRT)begin-x86_64.o" "$@"
$(RUNTIME_DIR)/crtend.o:
	@$(call mkdirp,$(RUNTIME_DIR))
	cp "$(RUNTIME_CRT)end-x86_64.o" "$@"
$(RUNTIME_DIR)/$(notdir $(RUNTIME_RT)):
	@$(call mkdirp,$(RUNTIME_DIR))
	cp "$(RUNTIME_RT)" "$@"
$(RUNTIME_DIR)/%:
	@$(call mkdirp,$(RUNTIME_DIR))
	cp "$$($(CINZAC_CXX) -print-file-name=$*)" "$@"
endif

# Q15 (extensoes/DESENHO.md 6.2): a runtime para a glibc mínima, com que o cinzac estático do
# pacote do Linux liga os programas que usam extensões (os outros continuam estáticos com a musl).
# Roda num contêiner com a glibc 2.28 (manylinux_2_28, o gcc dele): a libcinzart, a libstdc++ e a
# libgcc estáticas (a exceção da GCC Runtime Library permite), os arquivos de partida da glibc
# (com a exceção da licença dela para eles) e as fachadas da glibc (distribuicao/fachadas_glibc.py)
GLIBC_DIR = $(LLVM_BIN)/runtime-glibc
GLIBC_OBJ = $(addprefix build/runtime-glibc/,$(RUNTIME_SRC:.cpp=.o))
build/runtime-glibc/%.o: %.cpp
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) $(RT_SECOES) -c $< -o $@

runtime-glibc: $(GLIBC_OBJ)
	@mkdir -p $(GLIBC_DIR)
	ar rcs $(GLIBC_DIR)/libcinzart.a $(GLIBC_OBJ)
	for f in crt1.o crti.o crtn.o libc_nonshared.a crtbegin.o crtend.o libgcc.a libgcc_eh.a libstdc++.a; do \
	    cp "$$($(CXX) -print-file-name=$$f)" "$(GLIBC_DIR)/$$f" || exit 1; done
	$(PYTHON) distribuicao/fachadas_glibc.py $(GLIBC_DIR)
	ls -la $(GLIBC_DIR)

# A suíte pelo cinzac com -O2, o otimizador do LLVM (o make test já roda tudo em -O0, pelo cinza)
test-llvm: cinzac
	./$(CINZAC_BIN) --confere-layout
	$(PYTHON) tests/run_tests.py --cinzac --O2

# cinzac e libcinzart com ASan/UBSan (REVISAO Q2): só no MSYS2 CLANG64, como o make debug.
# A suíte pelo cinzac de depuração, com o código gerado também instrumentado (--asan) e os
# programas ligados com o runtime do ASan pelo clang++ (o UBSan também interrompe o programa, senão
# o aviso dele passaria despercebido num teste que só confere a saída):
#   make cinzac-debug && make test-llvm-debug PYTHON=/c/Python313/python
cinzac-debug: CXXFLAGS = -std=c++20 -O1 -g -Wall -Wextra -fsanitize=address,undefined -DCINZA_CONFERE_REFS
cinzac-debug: CINZAC_STATIC =
ifneq ($(OS)$(MSYSTEM),)
# dinâmico (o ASan do mingw é uma DLL): o libxml2 vem da DLL, sem as funções vazias — e por isso
# o -lxml2 volta aqui (o LLVM_LIBS do Windows o tira desde o Q5)
cinzac-debug: CINZAC_LLD = llvm/ligador.cpp llvm/alvos_vazios.cpp
cinzac-debug: LDFLAGS := $(filter-out -static,$(LDFLAGS)) -lxml2
else
# Linux (o CI, revisão bruta, item 15): o LLVM do sistema, dinâmico, sem o lld embutido
cinzac-debug: LDFLAGS := $(filter-out -static,$(LDFLAGS))
endif
cinzac-debug: clean cinzac

# detect_container_overflow=0: o LLVM estático não é instrumentado, e as anotações dos contêineres da
# libc++ entre ele e o código instrumentado do cinzac dão falso positivo (o resto do ASan continua)
test-llvm-debug: export ASAN_OPTIONS = detect_container_overflow=0
test-llvm-debug:
	./$(CINZAC_BIN) --confere-layout
	CINZA_GXX=clang++ CINZA_LIGACAO="-fsanitize=address,undefined" UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1 $(PYTHON) tests/run_tests.py --cinzac --asan

# A gramática da extensão do VS Code (editor/vscode): os trechos que ela marca como
# inválidos nos .cinza do repositório têm de ser os esperados (usa o VS Code instalado)
test-vscode:
	$(PYTHON) editor/vscode/teste/conferir.py

# Q7: o livro num HTML e num PDF, em build/livro/ (o PDF pelo Chrome ou pelo Edge, sem janela;
# a variável NAVEGADOR escolhe outro)
livro:
	$(PYTHON) distribuicao/livro.py

# Testa mostrando tokens
test-tokens: $(TARGET_BIN)
	@echo "$(GREEN)Executando teste com tokens detalhados...$(NC)"
	./$(TARGET_BIN) --tokens program.cinza

# Testa mostrando AST
test-ast: $(TARGET_BIN)
	@echo "$(GREEN)Executando teste mostrando AST...$(NC)"
	./$(TARGET_BIN) --ast program.cinza

# Limpeza
clean:
	@echo "$(YELLOW)Limpando arquivos de compilação...$(NC)"
	-$(RM) $(call fixpath,$(OBJECTS) $(DEPS)) $(TARGET_BIN) $(call fixpath,$(UNIT_BIN) $(UNIT_TYPES) $(UNIT_GC))
	-$(call rmrf,$(CZ_DIR))
	-$(call rmrf,$(RT_DIR))
	-$(call rmrf,$(RUNTIME_DIR))
	-$(RM) $(call fixpath,$(CINZAC_BIN))
	@echo "$(GREEN)✓ Limpeza concluída!$(NC)"

# Rebuild completo
rebuild: clean all

# Instala dependências (se necessário)
deps:
	@echo "$(YELLOW)Verificando compilador C++20...$(NC)"
	@$(CXX) --version || (echo "$(RED)✗ g++ não encontrado!$(NC)" && exit 1)
	@echo "$(GREEN)✓ Compilador OK!$(NC)"

# Ajuda
help:
	@echo "Makefile do Compilador Cinza"
	@echo ""
	@echo "Targets disponíveis:"
	@echo "  make              - Compila o projeto"
	@echo "  make test         - Compila e roda a suíte em tests/ (pelo cinza, que compila pelo cinzac)"
	@echo "  make debug        - Recompila com -O0 -g e sanitizers"
	@echo "  make cinzac       - Compila o cinzac (backend LLVM) em llvm/bin/"
	@echo "  make test-llvm    - Roda a suíte pelo cinzac com -O2"
	@echo "  make test-vscode  - Confere a gramática da extensão do VS Code (editor/vscode)"
	@echo "  make livro        - Gera o livro em HTML e PDF (build/livro/)"
	@echo "  make cinzac-debug - cinzac e runtime com ASan/UBSan (MSYS2 CLANG64); depois make test-llvm-debug"
	@echo "  make test-tokens  - Mostra tokens detalhados"
	@echo "  make test-ast     - Mostra AST detalhada"
	@echo "  make clean        - Remove arquivos compilados"
	@echo "  make rebuild      - Limpa e recompila tudo"
	@echo "  make deps         - Verifica dependências"
	@echo "  make help         - Mostra esta ajuda"

.PHONY: all clean test test-tokens test-ast rebuild deps help debug cinzac test-llvm test-vscode livro cinzac-debug test-llvm-debug runtime-glibc
