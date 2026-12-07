#include "plataforma.h"
#include <cctype>
#include <cwctype>
#include <system_error>

// ============================================================================
// Pedaços dependentes do sistema operacional, isolados aqui para que o
// windows.h (e as macros dele: ERROR, min, max...) não chegue ao resto.
// ============================================================================

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>
#include <winioctl.h>   // FSCTL_SET_REPARSE_POINT (o WIN32_LEAN_AND_MEAN o deixa de fora)
#include <cwchar>
#include <cstring>
#include <vector>
#include <cstdio>
#include <fcntl.h>
#include <io.h>

namespace cinza {

namespace {
std::string utf8(const wchar_t* w) {
    const int n = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    if (n <= 1) return "";
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), n, nullptr, nullptr);
    return s;
}
}  // namespace

std::vector<std::string> argumentosUtf8(int argc, char* argv[]) {
    int n = 0;
    LPWSTR* w = CommandLineToArgvW(GetCommandLineW(), &n);
    std::vector<std::string> args;
    // a linha de comando do Windows é a verdade, mesmo que o argc do CRT difira dela (um CRT que
    // expande curingas): antes, a diferença fazia cair no argv da página de código ANSI, em que
    // '日' é '?' — um curinga (revisão bruta, item 20)
    if (!w || n < 1) {   // não deveria acontecer; fica com o que veio
        for (int i = 0; i < argc; ++i) args.emplace_back(argv[i]);
    } else {
        for (int i = 0; i < n; ++i) args.push_back(utf8(w[i]));
    }
    if (w) LocalFree(w);
    return args;
}

void preparaConsole() {
    SetConsoleOutputCP(CP_UTF8);   // força UTF-8 no terminal Windows
    SetConsoleCP(CP_UTF8);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
}

namespace {
// UTF-8 → UTF-16 direto, sem std::filesystem::path: um argumento é texto, não caminho, e a
// conversão de caminho da libstdc++ do MinGW (com que o cinza é compilado) perdia ou derrubava
// argumentos com caracteres de 3 e 4 bytes (revisão bruta, item 20: '日本', '😀')
std::wstring larga(const std::string& s) {
    if (s.empty()) return L"";
    const int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring w(static_cast<std::size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

// Um argumento na linha de comando do Windows, com as regras do CommandLineToArgvW: entre aspas
// só quando precisa (vazio, espaço, tabulação ou aspa) — o cmd não reconhece um comando interno
// entre aspas ("mklink") —, e então com as barras antes de uma aspa (ou do fim) dobradas
std::wstring citado(const std::wstring& a) {
    if (!a.empty() && a.find_first_of(L" \t\n\v\"") == std::wstring::npos) return a;
    std::wstring r = L"\"";
    std::size_t barras = 0;
    for (wchar_t c : a) {
        if (c == L'\\') { ++barras; continue; }
        if (c == L'"') r.append(barras * 2 + 1, L'\\');
        else r.append(barras, L'\\');
        barras = 0;
        r += c;
    }
    r.append(barras * 2, L'\\');
    return r + L"\"";
}

bool ehArquivo(const std::wstring& p) {
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// O caminho completo, com a normalização do próprio Windows: é o nome que o CreateProcess usaria
// ("x.bat " e "x.bat." viram "x.bat")
std::wstring completo(const std::wstring& p) {
    DWORD n = GetFullPathNameW(p.c_str(), 0, nullptr, nullptr);
    if (n == 0) return p;
    std::wstring w(n, L'\0');
    n = GetFullPathNameW(p.c_str(), n, w.data(), nullptr);
    w.resize(n);
    return w;
}

std::wstring extensaoMinuscula(const std::wstring& caminho) {
    const std::size_t barra = caminho.find_last_of(L"\\/");
    const std::wstring nome = barra == std::wstring::npos ? caminho : caminho.substr(barra + 1);
    const std::size_t ponto = nome.rfind(L'.');
    std::wstring e = ponto == std::wstring::npos ? L"" : nome.substr(ponto);
    for (wchar_t& c : e) c = static_cast<wchar_t>(towlower(c));
    return e;
}

bool absoluto(const std::wstring& p) {
    return (p.size() >= 3 && iswalpha(p[0]) && p[1] == L':' && (p[2] == L'\\' || p[2] == L'/')) ||
           (p.size() >= 2 && (p[0] == L'\\' || p[0] == L'/') && (p[1] == L'\\' || p[1] == L'/'));
}

// As pastas onde se procura um programa pelo nome: a do executável em execução, as do sistema
// e as do PATH que são caminhos absolutos — nunca a pasta atual, nem uma entrada relativa do PATH
std::vector<std::wstring> pastasDeBusca() {
    std::vector<std::wstring> r;
    std::wstring exe(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, exe.data(), static_cast<DWORD>(exe.size()));
    exe.resize(n);
    if (const std::size_t b = exe.find_last_of(L"\\/"); b != std::wstring::npos) r.push_back(exe.substr(0, b));
    wchar_t buf[MAX_PATH + 1];
    if (const UINT k = GetSystemDirectoryW(buf, MAX_PATH); k > 0 && k <= MAX_PATH) r.emplace_back(buf, k);
    if (const UINT k = GetWindowsDirectoryW(buf, MAX_PATH); k > 0 && k <= MAX_PATH) r.emplace_back(buf, k);
    const DWORD tam = GetEnvironmentVariableW(L"PATH", nullptr, 0);
    if (tam > 0) {
        std::wstring path(tam, L'\0');
        path.resize(GetEnvironmentVariableW(L"PATH", path.data(), tam));
        std::size_t i = 0;
        while (i <= path.size()) {
            std::size_t f = path.find(L';', i);
            if (f == std::wstring::npos) f = path.size();
            std::wstring e = path.substr(i, f - i);
            if (e.size() >= 2 && e.front() == L'"' && e.back() == L'"') e = e.substr(1, e.size() - 2);
            if (absoluto(e)) r.push_back(e);
            i = f + 1;
        }
    }
    return r;
}

// O executável que o nome designa (o caminho completo), ou vazio, com o motivo
std::wstring resolveExecutavel(const std::wstring& nome, Partida& motivo) {
    motivo = Partida::NaoAchou;
    if (nome.empty()) return L"";
    const bool com_pasta = nome.find_first_of(L"\\/:") != std::wstring::npos;
    const std::vector<std::wstring> pastas = com_pasta ? std::vector<std::wstring>{L""} : pastasDeBusca();
    std::vector<std::wstring> nomes;
    if (!extensaoMinuscula(nome).empty()) nomes.push_back(nome);
    nomes.push_back(nome + L".exe");
    nomes.push_back(nome + L".com");
    for (const std::wstring& pasta : pastas)
        for (const std::wstring& n : nomes) {
            const std::wstring c = pasta.empty() ? n : pasta + L"\\" + n;
            if (!ehArquivo(c)) continue;
            const std::wstring real = completo(c);
            const std::size_t barra = real.find_last_of(L"\\/");
            if (real.find(L':', barra == std::wstring::npos ? 0 : barra) != std::wstring::npos) continue;   // fluxo
            const std::wstring e = extensaoMinuscula(real);
            if (e == L".exe" || e == L".com") {
                motivo = Partida::Ok;
                return real;
            }
            if (e == L".bat" || e == L".cmd") {
                motivo = Partida::ScriptDoCmd;
                return L"";
            }
        }
    return L"";
}

HANDLE job_dos_filhos = nullptr;   // vinculaFilhos
}  // namespace

void vinculaFilhos() {
    if (job_dos_filhos) return;
    HANDLE j = CreateJobObjectW(nullptr, nullptr);   // não herdável: só este processo o segura
    if (!j) return;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION li{};
    li.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    if (!SetInformationJobObject(j, JobObjectExtendedLimitInformation, &li, sizeof li)) {
        CloseHandle(j);
        return;
    }
    job_dos_filhos = j;   // fecha com o processo: o Windows mata tudo o que está no job
}

int substituiProcesso(const std::vector<std::string>&) { return -1; }

bool executa(const std::vector<std::string>& args, int& codigo, std::string* saida, Partida* motivo,
             const std::string& pasta) {
    Partida m = Partida::NaoAchou;
    if (motivo) *motivo = m;
    if (args.empty()) return false;
    const std::wstring programa = resolveExecutavel(larga(args[0]), m);
    if (motivo) *motivo = m;
    if (programa.empty()) return false;
    std::wstring linha = citado(programa);
    for (std::size_t i = 1; i < args.size(); ++i) {
        linha += L' ';
        linha += citado(larga(args[i]));
    }
    STARTUPINFOW si{};
    si.cb = sizeof si;
    HANDLE ler = nullptr, escrever = nullptr;
    if (saida) {   // a saída padrão por um pipe; só a ponta de escrita é herdada
        SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
        if (!CreatePipe(&ler, &escrever, &sa, 0)) return false;
        SetHandleInformation(ler, HANDLE_FLAG_INHERIT, 0);
        si.dwFlags    = STARTF_USESTDHANDLES;
        si.hStdInput  = GetStdHandle(STD_INPUT_HANDLE);
        si.hStdOutput = escrever;
        si.hStdError  = GetStdHandle(STD_ERROR_HANDLE);
    }
    PROCESS_INFORMATION pi{};
    // o programa pelo caminho resolvido (lpApplicationName): o Windows não procura de novo; com o
    // job, ele começa suspenso e entra no job antes de rodar (os filhos dele também entram)
    const std::wstring pasta_w = pasta.empty() ? std::wstring() : larga(pasta);
    const BOOL iniciou = CreateProcessW(programa.c_str(), linha.data(), nullptr, nullptr, TRUE,
                                        job_dos_filhos ? CREATE_SUSPENDED : 0, nullptr,
                                        pasta.empty() ? nullptr : pasta_w.c_str(), &si, &pi);
    if (escrever) CloseHandle(escrever);   // senão o ReadFile nunca vê o fim
    if (!iniciou) {
        if (ler) CloseHandle(ler);
        return false;
    }
    if (job_dos_filhos) {
        AssignProcessToJobObject(job_dos_filhos, pi.hProcess);   // falhar (um Windows antigo) não impede rodar
        ResumeThread(pi.hThread);
    }
    if (motivo) *motivo = Partida::Ok;
    if (saida) {
        char buf[65536];
        DWORD n = 0;
        while (ReadFile(ler, buf, sizeof buf, &n, nullptr) && n > 0) saida->append(buf, n);
        CloseHandle(ler);
    }
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD c = 1;
    GetExitCodeProcess(pi.hProcess, &c);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    codigo = static_cast<int>(c);
    return true;
}

int executaProcesso(const std::vector<std::string>& args) {
    int codigo = 0;
    return executa(args, codigo) ? codigo : -1;
}

int comPilhaGrande(int (*f)(int, char**), int argc, char** argv) { return f(argc, argv); }

void entradaESaidaBinarias() {
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
}

std::vector<std::pair<std::string, std::string>> ambienteTodo() {
    std::vector<std::pair<std::string, std::string>> r;
    wchar_t* bloco = GetEnvironmentStringsW();
    if (!bloco) return r;
    for (const wchar_t* p = bloco; *p; p += std::wcslen(p) + 1) {
        const std::wstring e = p;
        const std::size_t igual = e.find(L'=', 1);   // "=C:=C:\..." são do cmd, sem nome
        if (e[0] == L'=' || igual == std::wstring::npos) continue;
        r.emplace_back(utf8(e.substr(0, igual).c_str()), utf8(e.substr(igual + 1).c_str()));
    }
    FreeEnvironmentStringsW(bloco);
    return r;
}

std::string caminhoDoExecutavel() {
    std::wstring w(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, w.data(), static_cast<DWORD>(w.size()));
    w.resize(n);
    return utf8(w.c_str());
}

bool ambienteUtf8(const char* nome, std::string& valor) {
    const std::wstring wnome = caminhoUtf8(nome).wstring();
    const DWORD n = GetEnvironmentVariableW(wnome.c_str(), nullptr, 0);
    if (n == 0) return false;
    std::wstring w(n, L'\0');
    const DWORD lidos = GetEnvironmentVariableW(wnome.c_str(), w.data(), n);
    w.resize(lidos);
    valor = utf8(w.c_str());
    return true;
}

// No Windows o _wstat (usado pelo std::filesystem do MinGW) converte a data do
// arquivo pelo horário local e respeita a variável TZ, enquanto o relógio do
// sistema não: com TZ definida a data saía deslocada. FILETIME já é UTC.
bool dataModificacao(const std::filesystem::path& p, std::int64_t& segundos) {
    WIN32_FILE_ATTRIBUTE_DATA dados;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &dados)) return false;
    ULARGE_INTEGER ft;
    ft.LowPart  = dados.ftLastWriteTime.dwLowDateTime;
    ft.HighPart = dados.ftLastWriteTime.dwHighDateTime;
    // FILETIME: intervalos de 100 ns desde 1601-01-01 UTC
    constexpr std::int64_t DE_1601_A_1970 = 11644473600LL;
    segundos = static_cast<std::int64_t>(ft.QuadPart / 10000000ULL) - DE_1601_A_1970;
    return true;
}

bool instanteDoArquivo(const std::filesystem::path& p, std::int64_t& instante) {
    WIN32_FILE_ATTRIBUTE_DATA dados;
    if (!GetFileAttributesExW(p.c_str(), GetFileExInfoStandard, &dados)) return false;
    ULARGE_INTEGER ft;
    ft.LowPart  = dados.ftLastWriteTime.dwLowDateTime;
    ft.HighPart = dados.ftLastWriteTime.dwHighDateTime;
    instante = static_cast<std::int64_t>(ft.QuadPart);
    return true;
}

bool copiaArquivo(const std::filesystem::path& de, const std::filesystem::path& para, std::error_code& ec) {
    // o CopyFile leva a data; um destino somente leitura (copiado assim de uma origem somente
    // leitura) impediria a troca seguinte
    const DWORD a = GetFileAttributesW(para.c_str());
    if (a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_READONLY))
        SetFileAttributesW(para.c_str(), a & ~FILE_ATTRIBUTE_READONLY);
    if (!CopyFileW(de.c_str(), para.c_str(), FALSE)) {
        ec = std::error_code(static_cast<int>(GetLastError()), std::system_category());
        return false;
    }
    const DWORD b = GetFileAttributesW(para.c_str());
    if (b != INVALID_FILE_ATTRIBUTES && (b & FILE_ATTRIBUTE_READONLY))
        SetFileAttributesW(para.c_str(), b & ~FILE_ATTRIBUTE_READONLY);
    return true;
}

bool ehLink(const std::filesystem::path& p) {
    const DWORD a = GetFileAttributesW(p.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_REPARSE_POINT);
}

bool criaLinkDePasta(const std::filesystem::path& link, const std::filesystem::path& alvo, std::error_code& ec) {
    // uma junção: um ponto de reparse do tipo "mount point" numa pasta vazia, com o alvo no formato
    // do NT (\??\C:\...) e o nome para mostrar. O cabeçalho do buffer não está nos cabeçalhos do
    // MinGW fora do DDK: montado aqui
    std::wstring cheio(MAX_PATH, L'\0');
    DWORD n = GetFullPathNameW(alvo.c_str(), static_cast<DWORD>(cheio.size()), cheio.data(), nullptr);
    if (n >= cheio.size()) {
        cheio.resize(n + 1);
        n = GetFullPathNameW(alvo.c_str(), static_cast<DWORD>(cheio.size()), cheio.data(), nullptr);
    }
    if (n == 0) {
        ec = std::error_code(static_cast<int>(GetLastError()), std::system_category());
        return false;
    }
    cheio.resize(n);
    if (cheio.rfind(L"\\\\?\\", 0) == 0) cheio.erase(0, 4);
    while (cheio.size() > 3 && cheio.back() == L'\\') cheio.pop_back();
    if (cheio.size() < 3 || cheio[1] != L':') {   // uma pasta de rede não aceita junção
        ec = std::make_error_code(std::errc::not_supported);
        return false;
    }
    const std::wstring nt = L"\\??\\" + cheio;
    const std::size_t bytes_nt = nt.size() * sizeof(wchar_t), bytes_nome = cheio.size() * sizeof(wchar_t);
    const std::size_t dados = 8 + bytes_nt + sizeof(wchar_t) + bytes_nome + sizeof(wchar_t);
    if (dados > 16 * 1024 - 8) {
        ec = std::make_error_code(std::errc::filename_too_long);
        return false;
    }
    std::vector<unsigned char> buf(8 + dados, 0);
    auto poe16 = [&](std::size_t em, std::size_t v) {
        buf[em] = static_cast<unsigned char>(v & 0xff);
        buf[em + 1] = static_cast<unsigned char>((v >> 8) & 0xff);
    };
    const DWORD tag = IO_REPARSE_TAG_MOUNT_POINT;
    std::memcpy(buf.data(), &tag, 4);
    poe16(4, dados);                              // ReparseDataLength
    poe16(8, 0);                                  // SubstituteNameOffset
    poe16(10, bytes_nt);                          // SubstituteNameLength
    poe16(12, bytes_nt + sizeof(wchar_t));        // PrintNameOffset
    poe16(14, bytes_nome);                        // PrintNameLength
    std::memcpy(buf.data() + 16, nt.data(), bytes_nt);
    std::memcpy(buf.data() + 16 + bytes_nt + sizeof(wchar_t), cheio.data(), bytes_nome);
    if (!CreateDirectoryW(link.c_str(), nullptr)) {
        ec = std::error_code(static_cast<int>(GetLastError()), std::system_category());
        return false;
    }
    HANDLE h = CreateFileW(link.c_str(), GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                           FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    DWORD devolvidos = 0;
    const bool ok = h != INVALID_HANDLE_VALUE &&
                    DeviceIoControl(h, FSCTL_SET_REPARSE_POINT, buf.data(), static_cast<DWORD>(buf.size()), nullptr, 0,
                                    &devolvidos, nullptr);
    const DWORD erro = ok ? 0 : GetLastError();
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!ok) {
        RemoveDirectoryW(link.c_str());
        ec = std::error_code(static_cast<int>(erro), std::system_category());
        return false;
    }
    return true;
}

} // namespace cinza

#else
#include <chrono>
#include <cstdlib>
#include <climits>
#include <cerrno>
#include <fcntl.h>
#include <csignal>
#include <pthread.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif

extern char** environ;

namespace cinza {

std::vector<std::string> argumentosUtf8(int argc, char* argv[]) {
    return std::vector<std::string>(argv, argv + argc);
}

void preparaConsole() {}

namespace {
bool vincula_filhos = false;   // vinculaFilhos

// O programa pelo nome (itens 4 e 5 da revisão bruta): com '/', o próprio caminho; sem, as
// pastas ABSOLUTAS do PATH (uma entrada vazia ou relativa — que o execvp leria como a pasta
// atual — fica de fora)
std::string resolveExecutavel(const std::string& nome) {
    if (nome.empty()) return "";
    if (nome.find('/') != std::string::npos) return nome;
    const char* p = std::getenv("PATH");
    const std::string path = p ? p : "/usr/local/bin:/usr/bin:/bin";
    std::size_t i = 0;
    while (i <= path.size()) {
        std::size_t f = path.find(':', i);
        if (f == std::string::npos) f = path.size();
        const std::string pasta = path.substr(i, f - i);
        i = f + 1;
        if (pasta.empty() || pasta[0] != '/') continue;
        const std::string c = pasta + "/" + nome;
        struct stat st;
        if (stat(c.c_str(), &st) == 0 && S_ISREG(st.st_mode) && access(c.c_str(), X_OK) == 0) return c;
    }
    return "";
}
}  // namespace

void vinculaFilhos() { vincula_filhos = true; }

int substituiProcesso(const std::vector<std::string>& args) {
    if (args.empty()) return -1;
    const std::string programa = resolveExecutavel(args[0]);
    if (programa.empty()) return -1;
    std::vector<char*> v;
    for (const auto& a : args) v.push_back(const_cast<char*>(a.c_str()));
    v.push_back(nullptr);
    execv(programa.c_str(), v.data());
    return -1;
}

bool executa(const std::vector<std::string>& args, int& codigo, std::string* saida, Partida* motivo,
             const std::string& pasta) {
    if (motivo) *motivo = Partida::NaoAchou;
    if (args.empty()) return false;
    const std::string programa = resolveExecutavel(args[0]);
    if (programa.empty()) return false;
    const pid_t pai = getpid();
    // falha do execv: o errno volta por um pipe que o exec fecha (O_CLOEXEC) se der certo
    int aviso[2];
    if (pipe(aviso) < 0) return false;
    fcntl(aviso[0], F_SETFD, FD_CLOEXEC);
    fcntl(aviso[1], F_SETFD, FD_CLOEXEC);
    int saida_fd[2] = {-1, -1};
    if (saida && pipe(saida_fd) < 0) {
        close(aviso[0]);
        close(aviso[1]);
        return false;
    }
    std::vector<char*> v;
    for (const auto& a : args) v.push_back(const_cast<char*>(a.c_str()));
    v.push_back(nullptr);
    const pid_t pid = fork();
    if (pid == 0) {
        close(aviso[0]);
#ifdef __linux__
        // item 3: o filho morre com o pai (o cinza que o iniciou); se o pai já morreu, sai
        if (vincula_filhos && (prctl(PR_SET_PDEATHSIG, SIGKILL) != 0 || getppid() != pai)) _exit(127);
#endif
        (void)pai;
        if (saida) {
            dup2(saida_fd[1], STDOUT_FILENO);
            close(saida_fd[0]);
            close(saida_fd[1]);
        }
        if (!pasta.empty() && chdir(pasta.c_str()) != 0) {
            const int e = errno;
            (void)!write(aviso[1], &e, sizeof e);
            _exit(127);
        }
        execv(programa.c_str(), v.data());
        const int e = errno;
        (void)!write(aviso[1], &e, sizeof e);
        _exit(127);
    }
    close(aviso[1]);
    if (saida) close(saida_fd[1]);
    if (pid < 0) {
        close(aviso[0]);
        if (saida) close(saida_fd[0]);
        return false;
    }
    int e = 0;
    const ssize_t lido = read(aviso[0], &e, sizeof e);
    close(aviso[0]);
    if (saida) {
        char buf[65536];
        for (ssize_t n; (n = read(saida_fd[0], buf, sizeof buf)) > 0;) saida->append(buf, static_cast<std::size_t>(n));
        close(saida_fd[0]);
    }
    int estado = 0;
    pid_t w;
    while ((w = waitpid(pid, &estado, 0)) < 0 && errno == EINTR) {}
    if (w < 0) return false;
    if (lido == static_cast<ssize_t>(sizeof e)) return false;   // o exec falhou
    codigo = WIFEXITED(estado) ? WEXITSTATUS(estado) : 128 + WTERMSIG(estado);
    if (motivo) *motivo = Partida::Ok;
    return true;
}

int executaProcesso(const std::vector<std::string>& args) {
    int codigo = 0;
    return executa(args, codigo) ? codigo : -1;
}

namespace {
struct Chamada {
    int (*f)(int, char**);
    int    argc;
    char** argv;
    int    resultado;
};
void* rodaChamada(void* p) {
    auto* c = static_cast<Chamada*>(p);
    c->resultado = c->f(c->argc, c->argv);
    return nullptr;
}
}  // namespace

int comPilhaGrande(int (*f)(int, char**), int argc, char** argv) {
    pthread_attr_t atributos;
    pthread_attr_init(&atributos);
    pthread_attr_setstacksize(&atributos, std::size_t{64} << 20);
    Chamada c{f, argc, argv, 0};
    pthread_t t;
    const bool criou = pthread_create(&t, &atributos, rodaChamada, &c) == 0;
    pthread_attr_destroy(&atributos);
    if (!criou) return f(argc, argv);   // sem a thread, na pilha que houver
    pthread_join(t, nullptr);
    return c.resultado;
}

void entradaESaidaBinarias() {}

std::vector<std::pair<std::string, std::string>> ambienteTodo() {
    std::vector<std::pair<std::string, std::string>> r;
    for (char** p = environ; p && *p; ++p) {
        const std::string e = *p;
        const std::size_t igual = e.find('=');
        if (igual == std::string::npos || igual == 0) continue;
        r.emplace_back(e.substr(0, igual), e.substr(igual + 1));
    }
    return r;
}

std::string caminhoDoExecutavel() {
    char buf[PATH_MAX];
    const ssize_t n = readlink("/proc/self/exe", buf, sizeof buf - 1);
    return n > 0 ? std::string(buf, static_cast<std::size_t>(n)) : std::string();
}

bool ambienteUtf8(const char* nome, std::string& valor) {
    const char* v = std::getenv(nome);
    if (!v) return false;
    valor = v;
    return true;
}

// Pelo stat do POSIX (o st_mtime já é UTC, em segundos): o clock_cast do C++20 não existe na libc++,
// com que o runtime do Linux é compilado (Q5)
bool dataModificacao(const std::filesystem::path& p, std::int64_t& segundos) {
    struct stat st;
    if (stat(p.c_str(), &st) != 0) return false;
    segundos = static_cast<std::int64_t>(st.st_mtime);
    return true;
}

bool instanteDoArquivo(const std::filesystem::path& p, std::int64_t& instante) {
    struct stat st;
    if (stat(p.c_str(), &st) != 0) return false;
    instante = static_cast<std::int64_t>(st.st_mtim.tv_sec) * 1000000000LL + st.st_mtim.tv_nsec;
    return true;
}

bool copiaArquivo(const std::filesystem::path& de, const std::filesystem::path& para, std::error_code& ec) {
    std::filesystem::copy_file(de, para, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return false;
    struct stat st;
    if (stat(de.c_str(), &st) != 0) return true;   // copiado; só a data ficou de fora
    const struct timespec tempos[2] = {st.st_atim, st.st_mtim};
    utimensat(AT_FDCWD, para.c_str(), tempos, 0);
    return true;
}

bool ehLink(const std::filesystem::path& p) {
    struct stat st;
    return lstat(p.c_str(), &st) == 0 && S_ISLNK(st.st_mode);
}

bool criaLinkDePasta(const std::filesystem::path& link, const std::filesystem::path& alvo, std::error_code& ec) {
    std::filesystem::create_directory_symlink(std::filesystem::absolute(alvo, ec), link, ec);
    return !ec;
}

} // namespace cinza
#endif

namespace cinza {

std::filesystem::path caminhoUtf8(const std::string& s) {
    return std::filesystem::path(std::u8string(s.begin(), s.end()));
}

std::string textoCaminho(const std::filesystem::path& p) {
    const std::u8string u = p.generic_u8string();
    return std::string(u.begin(), u.end());
}

bool ehScriptDoCmd(const std::string& programa) {
    std::string nome = programa.substr(programa.find_last_of("/\\") == std::string::npos
                                           ? 0 : programa.find_last_of("/\\") + 1);
    if (const std::size_t f = nome.find(':'); f != std::string::npos) nome.resize(f);   // um fluxo ::$DATA
    while (!nome.empty() && (nome.back() == '.' || nome.back() == ' ')) nome.pop_back();
    const std::size_t ponto = nome.rfind('.');
    if (ponto == std::string::npos) return false;
    std::string e = nome.substr(ponto);
    for (char& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return e == ".bat" || e == ".cmd";
}

void apagaArvore(const std::filesystem::path& p, std::error_code& ec) {
    namespace fs = std::filesystem;
    auto anota = [&](const std::error_code& e) {
        if (e && !ec) ec = e;
    };
#ifdef _WIN32
    const DWORD a = GetFileAttributesW(p.c_str());
    if (a == INVALID_FILE_ATTRIBUTES) return;   // não existe
    const bool pasta = (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    auto apagaUm = [&](DWORD atributos, bool eh_pasta) {
        // o somente leitura impede o DeleteFile e o RemoveDirectory
        if (atributos & FILE_ATTRIBUTE_READONLY) SetFileAttributesW(p.c_str(), atributos & ~FILE_ATTRIBUTE_READONLY);
        // uma junção ou um link de pasta é uma pasta para o RemoveDirectory, que tira só o link
        if (!(eh_pasta ? RemoveDirectoryW(p.c_str()) : DeleteFileW(p.c_str())))
            anota(std::error_code(static_cast<int>(GetLastError()), std::system_category()));
    };
    if ((a & FILE_ATTRIBUTE_REPARSE_POINT) || !pasta) {   // um link (de qualquer tipo) ou um arquivo
        apagaUm(a, pasta);
        return;
    }
#else
    std::error_code e;
    const fs::file_status st = fs::symlink_status(p, e);
    if (e || st.type() == fs::file_type::not_found) return;
    if (st.type() != fs::file_type::directory) {   // um arquivo ou um link (o link sai, o alvo fica)
        fs::remove(p, e);
        anota(e);
        return;
    }
#endif
    std::vector<fs::path> filhos;
    std::error_code ei;
    for (auto it = fs::directory_iterator(p, ei); !ei && it != fs::directory_iterator(); it.increment(ei))
        filhos.push_back(it->path());
    anota(ei);
    for (const fs::path& f : filhos) apagaArvore(f, ec);
#ifdef _WIN32
    apagaUm(GetFileAttributesW(p.c_str()), true);
#else
    fs::remove(p, e);
    anota(e);
#endif
}

} // namespace cinza
