function Get-ReferenceCacheKey([string]$Repository) {
    # Skip reuse and publication for dirty inputs rather than keying an incomplete diff.
    $dirty = & git -C $Repository status --porcelain --untracked-files=all -- src native/reference
    if ($LASTEXITCODE) { throw 'Could not check browser reference inputs.' }
    if ($dirty) { return }
    $trees = & git -C $Repository rev-parse HEAD:src HEAD:native/reference
    if ($LASTEXITCODE) { throw 'Could not identify browser reference input trees.' }
    $nodeVersion = & node.exe --version
    if ($LASTEXITCODE) { throw 'Could not identify the Node version.' }
    $inputs = [Text.Encoding]::UTF8.GetBytes((@($trees) + $nodeVersion) -join "`n")
    $sha = [Security.Cryptography.SHA256]::Create()
    try {
        return [BitConverter]::ToString($sha.ComputeHash($inputs)).Replace('-', '').ToLowerInvariant()
    } finally { $sha.Dispose() }
}

function Lock-ReferenceCache([string]$Root) {
    # Serialize entry discovery, publication and pruning across worktrees. Capture happens outside this lock.
    $path = Join-Path $Root '.cache.lock'
    $clock = [Diagnostics.Stopwatch]::StartNew()
    while ($true) {
        try { return [IO.File]::Open($path, 'OpenOrCreate', 'ReadWrite', 'None') }
        catch [IO.IOException] {
            if ($clock.Elapsed.TotalSeconds -ge 10) { throw }
            Start-Sleep -Milliseconds 100
        }
    }
}

function Test-ReferenceCacheEntry([string]$Path) {
    $entry = Get-Item -LiteralPath $Path -ErrorAction SilentlyContinue
    return ($entry -and $entry.PSIsContainer -and !($entry.Attributes -band [IO.FileAttributes]::ReparsePoint) -and
        (Test-Path -LiteralPath (Join-Path $Path 'traces') -PathType Container) -and
        (Test-Path -LiteralPath (Join-Path $Path 'windows') -PathType Container))
}

function Remove-ReferenceCacheEntry([string]$Root, [string]$Path) {
    $entry = Get-Item -LiteralPath $Path
    if (!$entry.PSIsContainer -or $entry.Parent.FullName -ne [IO.Path]::GetFullPath($Root) -or
        $entry.Attributes -band [IO.FileAttributes]::ReparsePoint -or
        $entry.Name -cnotmatch '^(?:[a-f0-9]{64}|\.(?:incoming|old)-[a-f0-9]{32})$') {
        throw "Refusing to remove unexpected cache entry: $Path"
    }
    Remove-Item -LiteralPath $entry.FullName -Recurse -Force
}

function Lock-UnusedReferenceEntry([string]$Path) {
    try { return [IO.File]::Open("$Path.lease", 'OpenOrCreate', 'ReadWrite', 'None') }
    catch [IO.IOException] { return $null }
}

function Remove-OldReferenceEntries([string]$Root) {
    # The caller holds the cache lock so an eviction cannot race a new reader.
    $old = Get-ChildItem -LiteralPath $Root -Directory |
        Where-Object { $_.Name -cmatch '^[a-f0-9]{64}$' -and !($_.Attributes -band [IO.FileAttributes]::ReparsePoint) } |
        Sort-Object LastWriteTimeUtc -Descending | Select-Object -Skip 5
    foreach ($entry in $old) {
        $lease = Lock-UnusedReferenceEntry $entry.FullName
        if (!$lease) { continue }
        try { Remove-ReferenceCacheEntry $Root $entry.FullName }
        finally { $lease.Dispose() }
        Remove-Item -LiteralPath "$($entry.FullName).lease"
    }
}

function Open-ReferenceCacheEntry([string]$Root, [string]$Key) {
    $gate = Lock-ReferenceCache $Root
    try {
        Remove-OldReferenceEntries $Root
        $path = Join-Path $Root $Key
        if (Test-ReferenceCacheEntry $path) {
            # Open readers share this file with one another and exclude an eviction or refresh.
            return [IO.File]::Open("$path.lease", 'OpenOrCreate', 'ReadWrite', 'ReadWrite')
        }
    } finally { $gate.Dispose() }
}

function Publish-ReferenceCacheEntry([string]$Root, [string]$Key, [string]$Source, [bool]$Refresh) {
    $suffix = [guid]::NewGuid().ToString('N')
    $incoming = Join-Path $Root ".incoming-$suffix"
    $destination = Join-Path $Root $Key
    $old = Join-Path $Root ".old-$suffix"
    $null = New-Item -ItemType Directory -Path $incoming
    try {
        foreach ($part in 'traces', 'windows') {
            Copy-Item -LiteralPath (Join-Path $Source $part) -Destination $incoming -Recurse
        }
        $gate = Lock-ReferenceCache $Root
        try {
            if (Test-Path -LiteralPath $destination) {
                if (!$Refresh -and (Test-ReferenceCacheEntry $destination)) { return }
                $lease = Lock-UnusedReferenceEntry $destination
                if (!$lease) { return } # A concurrent reader keeps the complete corpus for this key.
                try {
                    [IO.Directory]::Move($destination, $old)
                    try { [IO.Directory]::Move($incoming, $destination) }
                    catch {
                        [IO.Directory]::Move($old, $destination)
                        throw
                    }
                    Remove-ReferenceCacheEntry $Root $old
                } finally { $lease.Dispose() }
            } else {
                [IO.Directory]::Move($incoming, $destination)
            }
            Remove-OldReferenceEntries $Root
        } finally { $gate.Dispose() }
    } finally {
        if (Test-Path -LiteralPath $incoming) { Remove-ReferenceCacheEntry $Root $incoming }
    }
}
