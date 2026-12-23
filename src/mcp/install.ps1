$ErrorActionPreference = 'Stop'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../..')).Path
$venv = Join-Path $root '.build-cache/mcp-env'
$python = Join-Path $venv 'Scripts/python.exe'
if (!(Test-Path -LiteralPath $python)) {
    python -m venv $venv
    if ($LASTEXITCODE) {throw 'Python 3.12 is required for this setup.'}
}
& $python -m pip install -r (Join-Path $PSScriptRoot 'requirements.txt')
if ($LASTEXITCODE) {throw 'Cannot install the MCP dependencies.'}
codex mcp add lazytool -- $python (Join-Path $PSScriptRoot 'server.py')
if ($LASTEXITCODE) {throw 'Codex MCP registration failed.'}
