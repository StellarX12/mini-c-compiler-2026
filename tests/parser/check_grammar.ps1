#  slr-parser-phase-1：【编写文法文件】，检查文法读取、拓广和错误位置。
$ErrorActionPreference = 'Stop'
$exe = './tmp/build/grammar_dump.exe'
$dump = & $exe rules/grammar.txt
if ($LASTEXITCODE -ne 0 -or $dump.Count -ne 39 -or
    $dump[0] -cne '(0) __START__ -> S' -or
    $dump[4] -cne '(4) StatementList -> EPS' -or
    $dump[37] -cne '(37) Factor -> ( Expr )' -or
    $dump[-1] -cne 'Productions: 38, terminals: 26, nonterminals: 17') {
    throw 'Unexpected mini-C grammar'
}

$file = "tmp/build/check-$PID.txt"
$cases = @(
    @('S -> EPS', '0:0: Missing'),
    @("%start S`n%start A", '2:1: Expected'),
    @("%start X`nS -> EPS", '1:8: Invalid'),
    @("%start S`nS -> A", '2:6: Undefined'),
    @("%start S`nS -> EPS S", '2:6: Invalid'),
    @("%start S`nS ->", '2:1: Expected'),
    @("%start S`nS => S", '2:1: Expected'),
    @("%start S`n%token S`nS -> EPS", '3:1: Terminal'),
    @("%start S`n%token EOF", '2:8: Reserved'),
    @("%start S`nS -> __START__", '2:6: Invalid'),
    @("%start S`n%token x x", '2:10: Reserved'),
    @("%start S`n%token", '2:1: Empty')
)
try {
    Set-Content -LiteralPath $file -Encoding utf8 -Value "%start Root`r`nRoot -> A`r`nA -> x`r`n%token x"
    $small = & $exe $file
    if ($LASTEXITCODE -ne 0 -or $small[0] -cne '(0) __START__ -> Root' -or
        $small[2] -cne '(2) A -> x') { throw 'Forward reference failed' }
    foreach ($case in $cases) {
        Set-Content -LiteralPath $file -Encoding utf8 -Value $case[0]
        $ErrorActionPreference = 'Continue'
        $message = & $exe $file 2>&1 | Out-String
        $ErrorActionPreference = 'Stop'
        if ($LASTEXITCODE -ne 1 -or !$message.Contains($case[1])) {
            throw "Expected $($case[1]), got $message"
        }
    }
    Write-Output "Passed 2 valid and $($cases.Count) invalid grammars."
} finally {
    Remove-Item -LiteralPath $file -ErrorAction SilentlyContinue
}
