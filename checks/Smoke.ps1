param([string]$Executable = "$PSScriptRoot\..\build-ascii\SmartNotes.exe")
$ErrorActionPreference = 'Stop'
$executablePath = (Resolve-Path -LiteralPath $Executable).Path
$utf8 = [System.Text.UTF8Encoding]::new($false)
$workPath = Join-Path $PSScriptRoot ('work\run-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Force -Path $workPath | Out-Null
$script:runNumber = 0
$script:passed = 0

function Assert-True($Condition, [string]$Message) {
    if (!$Condition) { throw "ПРОВЕРКА НЕ ПРОЙДЕНА: $Message" }
    $script:passed++
}

function Invoke-App([string]$Directory, [string[]]$Lines) {
    New-Item -ItemType Directory -Force -Path $Directory | Out-Null
    $info = [System.Diagnostics.ProcessStartInfo]::new()
    $info.FileName = $executablePath
    $info.WorkingDirectory = $Directory
    $info.UseShellExecute = $false
    $info.CreateNoWindow = $true
    $info.RedirectStandardInput = $true
    $info.RedirectStandardOutput = $true
    $info.RedirectStandardError = $true
    $info.StandardInputEncoding = $utf8
    $info.StandardOutputEncoding = $utf8
    $info.StandardErrorEncoding = $utf8
    $process = [System.Diagnostics.Process]::new()
    $process.StartInfo = $info
    try {
        [void]$process.Start()
        $outputTask = $process.StandardOutput.ReadToEndAsync()
        $errorTask = $process.StandardError.ReadToEndAsync()
        $process.StandardInput.Write(($Lines -join "`n") + "`n")
        $process.StandardInput.Close()
        if (!$process.WaitForExit(20000)) { $process.Kill(); throw 'Превышено время ожидания.' }
        $result = [pscustomobject]@{
            Code = $process.ExitCode
            Output = $outputTask.GetAwaiter().GetResult()
            Error = $errorTask.GetAwaiter().GetResult()
        }
        $script:runNumber++
        [IO.File]::WriteAllText((Join-Path $workPath "$script:runNumber-output.txt"),
            $result.Output + $result.Error, $utf8)
        return $result
    } finally { $process.Dispose() }
}

function Read-Store([string]$Directory) {
    return Get-Content -LiteralPath (Join-Path $Directory 'data\notes.json') -Raw -Encoding utf8 | ConvertFrom-Json
}

function Write-Store([string]$Directory, $Store) {
    New-Item -ItemType Directory -Force -Path (Join-Path $Directory 'data') | Out-Null
    [IO.File]::WriteAllText((Join-Path $Directory 'data\notes.json'),
        (ConvertTo-Json -InputObject $Store -Depth 10), $utf8)
}

function New-Record([long]$Id, [string]$Title, [string]$Content) {
    return @{id=$Id; title=$Title; content=$Content; category='Проверка'; tags=@();
        createdAt='2026-11-25 12:00:00'; updatedAt='2026-11-25 12:00:00'}
}

$main = Join-Path $workPath 'основные сценарии'
$result = Invoke-App $main @('2','0')
Assert-True ($result.Code -eq 0 -and $result.Output.Contains('Заметок нет.')) 'Первый запуск без файла'
$store = Read-Store $main
Assert-True ($store.nextId -eq 1 -and $store.notes.Count -eq 0) 'Создан пустой JSON'
$result = Invoke-App $main @('1','Алгоритмы','Сортировка массива.','ЁЖ в ЛЕСУ','/конец',
    'Программирование','C++, ЁЖ, C++, ёж',
    '1','Сортировка','Сортировка массива быстро.','/конец','Программирование','C++, Сортировка',
    '1','Покупки','Молоко хлеб.','/конец','Быт','Дом','0')
Assert-True ($result.Code -eq 0 -and $result.Output.Contains('ID: 3')) 'Создание трёх заметок с русским вводом'
$store = Read-Store $main
Assert-True ($store.notes.Count -eq 3 -and $store.nextId -eq 4) 'Сохранены три уникальных ID'
Assert-True ($store.notes[0].content -eq "Сортировка массива.`nЁЖ в ЛЕСУ") 'Многострочный русский текст'
Assert-True ($store.notes[0].tags.Count -eq 2) 'Нормализация и удаление повторных тегов'
$result = Invoke-App $main @('2','3','1','6','сортировка массива','7','1','8','1',
    'пРОГРАММИРОВАНИЕ','8','2','c++','0')
Assert-True ($result.Output.Contains('ЁЖ в ЛЕСУ') -and $result.Output.Contains('Количество заметок: 3')) 'Перезапуск и просмотр'
Assert-True ($result.Output.Contains('Найдено заметок: 2') -and $result.Output.Contains('Найдено заметок: 1')) 'Поиск и похожие заметки'
Assert-True ([regex]::Matches($result.Output, 'Количество заметок: 2').Count -eq 2) 'Фильтрация по категории и тегу без учёта регистра'
$result = Invoke-App $main @('6','ёЖ','6','Ёж','6','','6','несуществующееслово','6','!!!','0')
Assert-True ([regex]::Matches($result.Output, 'Найдено заметок: 1').Count -eq 2) 'Ё/ё и русский регистр'
Assert-True ([regex]::Matches($result.Output, 'Введите хотя бы одно слово').Count -eq 2) 'Пустой запрос и пунктуация'
Assert-True ($result.Output.Contains('Подходящих заметок не найдено.')) 'Неизвестные слова'
Start-Sleep -Milliseconds 1100
$result = Invoke-App $main @('4','1','Изменённая заметка','Космос ракета','/конец','Наука','Ракета',
    '6','ёж','6','ракета','0')
$edited = Read-Store $main
Assert-True ($edited.notes[0].title -eq 'Изменённая заметка' -and $edited.notes[0].category -eq 'Наука') 'Редактирование полей'
Assert-True ($edited.notes[0].createdAt -eq $store.notes[0].createdAt -and
    $edited.notes[0].updatedAt -ne $store.notes[0].updatedAt) 'Обновилась дата изменения'
Assert-True ($result.Output.Contains('Подходящих заметок не найдено.') -and
    $result.Output.Contains('[1] Изменённая заметка | сходство:')) 'Индекс обновлён после редактирования'
$result = Invoke-App $main @('4','1','','','','','0')
Assert-True ((Read-Store $main).notes[0].content -eq 'Космос ракета') 'Пустые поля оставляют данные без изменений'
$result = Invoke-App $main @('4','1','','/конец','-','-','0')
$edited = Read-Store $main
Assert-True ($edited.notes[0].content -eq '' -and $edited.notes[0].category -eq 'Без категории' -and
    $edited.notes[0].tags.Count -eq 0) 'Очистка текста, категории и тегов'
$result = Invoke-App $main @('5','2','нет','5','2','ДА','6','сортировка',
    '1','Новая','Текст','/конец','','','0')
$store = Read-Store $main
Assert-True ($result.Output.Contains('Удаление отменено.') -and $result.Output.Contains('Заметка удалена.')) 'Подтверждение удаления'
Assert-True ($result.Output.Contains('Подходящих заметок не найдено.')) 'Удалённая заметка исключена из индекса'
Assert-True ($store.nextId -eq 5 -and ($store.notes.id -contains 4) -and !($store.notes.id -contains 2)) 'Удалённые ID не выдаются повторно'
$result = Invoke-App $main @('xyz','9','3','abc','3','0','3','-1','3','1.5','3',
    '9999999999999999999999999999999','3','999','7','999','1','   ','8','9','8','1','','0')
Assert-True ($result.Code -eq 0 -and $result.Output.Contains('Неверный пункт меню.') -and
    $result.Output.Contains('ID должен быть') -and $result.Output.Contains('Заметка с таким ID не найдена.') -and
    $result.Output.Contains('Заголовок не может быть пустым.')) 'Неверные команды, ID, фильтры и пустой заголовок'
$result = Invoke-App $main @('1','Незавершённая','Текст')
Assert-True ((Read-Store $main).notes.Count -eq 3 -and $result.Output.Contains('Незавершённое действие отменено.')) 'Конец ввода отменяет незавершённое действие'

$filePath = Join-Path $main 'data\notes.json'
$beforeHash = (Get-FileHash -LiteralPath $filePath).Hash
$locked = [IO.File]::Open($filePath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::Read)
try {
    $result = Invoke-App $main @('1','Несохранённая','уникальныйтермин','/конец','','',
        '2','6','уникальныйтермин','0')
} finally { $locked.Dispose() }
Assert-True ($result.Output.Contains('Изменение отменено.') -and $result.Output.Contains('Количество заметок: 3') -and
    $result.Output.Contains('Подходящих заметок не найдено.')) 'Откат коллекции и индекса при ошибке замены'
Assert-True ((Get-FileHash -LiteralPath $filePath).Hash -eq $beforeHash) 'Исходный JSON сохранён при ошибке записи'
Assert-True (@(Get-ChildItem -LiteralPath (Join-Path $main 'data') -Filter '*.tmp.*').Count -eq 0) 'Временный файл убран после ошибки'

$math = Join-Path $workPath 'математика'
Write-Store $math @{nextId=4; notes=@((New-Record 1 'кот' 'кот пёс'),
    (New-Record 2 'пёс' 'птица'), (New-Record 3 '!!!' ''))}
$result = Invoke-App $math @('6','КОТ','0')
$score = [double]::Parse([regex]::Match($result.Output, 'сходство: ([0-9.]+)').Groups[1].Value,
    [Globalization.CultureInfo]::InvariantCulture)
$a = [Math]::Log(4.0/2.0)+1.0
$b = [Math]::Log(4.0/3.0)+1.0
$expected = 2*$a/[Math]::Sqrt(4*$a*$a+$b*$b)
Assert-True ([Math]::Abs($score-$expected) -lt 0.000001) 'Численная проверка TF-IDF по независимой формуле'
$result = Invoke-App $math @('6','пёс','7','1','7','3','0')
$scores = @([regex]::Matches($result.Output, 'сходство: ([0-9.]+)') | ForEach-Object {
    [double]::Parse($_.Groups[1].Value, [Globalization.CultureInfo]::InvariantCulture) })
$expectedFirst = $b/[Math]::Sqrt($b*$b+$a*$a)
$expectedSecond = $b/[Math]::Sqrt(4*$a*$a+$b*$b)
$expectedSimilar = $b*$b/([Math]::Sqrt(4*$a*$a+$b*$b)*[Math]::Sqrt($a*$a+$b*$b))
Assert-True ($scores.Count -eq 3 -and [Math]::Abs($scores[0]-$expectedFirst) -lt 0.000001 -and
    [Math]::Abs($scores[1]-$expectedSecond) -lt 0.000001 -and
    [Math]::Abs($scores[2]-$expectedSimilar) -lt 0.000001) 'Численные оценки, порядок результатов и единый косинус для похожих'
Assert-True (@($scores | Where-Object { $_ -lt 0 -or $_ -gt 1 -or [double]::IsNaN($_) }).Count -eq 0 -and
    $result.Output.Contains('Подходящих заметок не найдено.')) 'Оценки [0,1] и нулевой вектор'

$same = Join-Path $workPath 'одинаковые'
Write-Store $same @{nextId=3; notes=@((New-Record 1 'КОТ ЁЖ' ''),(New-Record 2 'кот ёж' ''))}
$result = Invoke-App $same @('6','кот ёж','7','1','0')
Assert-True ([regex]::Matches($result.Output, 'сходство: 1.000000').Count -eq 3 -and
    [regex]::Matches($result.Output, '\[1\].*сходство:').Count -eq 1) 'Идентичные векторы и исключение исходной заметки'
$single = Join-Path $workPath 'одна'
Write-Store $single @{nextId=2; notes=@((New-Record 1 'ЁЖ' ''))}
$result = Invoke-App $single @('6','ёж','7','1','0')
Assert-True ($result.Output.Contains('сходство: 1.000000') -and
    $result.Output.Contains('Подходящих заметок не найдено.')) 'Коллекция из одной заметки'

$invalid = Join-Path $workPath 'повреждённые'
New-Item -ItemType Directory -Force -Path (Join-Path $invalid 'data') | Out-Null
$invalidFile = Join-Path $invalid 'data\notes.json'
$badInputs = @('{сломано', '', '{"nextId":1,"notes":[]} лишнее', '{"nextId":1.5,"notes":[]}',
    '{"nextId":18446744073709551615,"notes":[]}',
    (ConvertTo-Json -Depth 10 -InputObject @{nextId=3;notes=@((New-Record 1 'A' ''),(New-Record 1 'B' ''))}),
    (ConvertTo-Json -Depth 10 -InputObject @{nextId=1;notes=@((New-Record 1 'A' ''))}),
    '{"nextId":2,"notes":[{"id":1}]}')
foreach ($bad in $badInputs) {
    [IO.File]::WriteAllText($invalidFile, $bad, $utf8)
    $hash = (Get-FileHash -LiteralPath $invalidFile).Hash
    $result = Invoke-App $invalid @('0')
    Assert-True ($result.Code -eq 1 -and $result.Error.Contains('Ошибка') -and
        (Get-FileHash -LiteralPath $invalidFile).Hash -eq $hash) 'Повреждённый JSON не перезаписан'
}

Write-Host "Проверки пройдены: $script:passed. Запусков приложения: $script:runNumber."
Write-Host "Журналы и отдельные тестовые хранилища: $workPath"
