# Benchmark: melhor de 5 execuções de cada programa de bench/ (em ms), compilado pelo cinzac em -O0
# (o que o `cinza prog.cinza` roda) e em -O2 (make cinzac antes). A saída dos dois tem de ser a
# mesma; programa que falha aparece como "-".
# Uso (na raiz do projeto): powershell -File bench/medir.ps1
# Q11: os mesmos programas em Python, para a ordem de grandeza: python bench/python/referencias.py
# (o tempo de uma rodada varia com a máquina; para comparar duas versões, rode-as intercaladas)
$cinzac = ".\llvm\bin\cinzac.exe"
$pasta  = Join-Path $env:TEMP "cinza_bench"
New-Item -ItemType Directory -Force $pasta | Out-Null

function Melhor($comando) {
    $tempos = @()
    $saida = ""
    for ($i = 0; $i -lt 5; $i++) {
        $t = Measure-Command { $script:saida = & $comando 2>$null }
        if ($LASTEXITCODE -ne 0) { return @("-", "", 0) }
        $tempos += $t.TotalMilliseconds
    }
    $m = ($tempos | Measure-Object -Minimum).Minimum
    return @(("{0:N0} ms" -f $m), ($script:saida -join " "), $m)
}

function Compila($programa, $opt) {
    $exe = Join-Path $pasta ($programa.BaseName + $opt + ".exe")
    & $cinzac $opt $programa.FullName -o $exe 2>$null
    if ($LASTEXITCODE -ne 0) { return @("-", "", 0) }
    return Melhor $exe
}

"{0,-16} {1,10} {2,10} {3,8}   {4}" -f "programa", "-O0", "-O2", "ganho", "saida"
foreach ($p in Get-ChildItem bench\*.cinza | Sort-Object Name) {
    $o0 = Compila $p "-O0"
    $o2 = Compila $p "-O2"
    $razao = if ($o2[2] -gt 0) { "{0:N1}x" -f ($o0[2] / $o2[2]) } else { "-" }
    $saida = $o0[1]
    if ($o2[2] -gt 0 -and $o2[1] -ne $o0[1]) { $saida = "DIFERE: -O0 [" + $o0[1] + "] -O2 [" + $o2[1] + "]" }
    "{0,-16} {1,10} {2,10} {3,8}   {4}" -f $p.Name, $o0[0], $o2[0], $razao, $saida
}
