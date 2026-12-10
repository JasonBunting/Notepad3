<#
.SYNOPSIS
  Generates compile_commands.json for clangd from Notepad2.vcxproj.

.DESCRIPTION
  MSBuild does not produce a compilation database. This script reads the
  source list, include directories and preprocessor definitions from
  Notepad2.vcxproj and writes compile_commands.json to the repository root,
  so clangd sees the same files and settings as the real build.

  Rerun it after adding or removing source files, or after changing include
  directories or definitions in the project. The output contains absolute
  paths and is ignored by git.

.EXAMPLE
  pwsh tools\gen-compile-commands.ps1
  pwsh tools\gen-compile-commands.ps1 -Configuration Release -Platform Win32
#>
[CmdletBinding()]
param(
  [ValidateSet('Debug', 'Release')]
  [string]$Configuration = 'Debug',

  [ValidateSet('Win32', 'x64')]
  [string]$Platform = 'x64'
)

$ErrorActionPreference = 'Stop'

$root    = Split-Path -Parent $PSScriptRoot
$project = Join-Path $root 'Notepad2.vcxproj'
$output  = Join-Path $root 'compile_commands.json'

[xml]$xml = Get-Content -LiteralPath $project -Raw
$ns = New-Object System.Xml.XmlNamespaceManager($xml.NameTable)
$ns.AddNamespace('m', 'http://schemas.microsoft.com/developer/msbuild/2003')

# The project only uses conditions of the form '$(Name)'=='Value'.
function Test-Condition([string]$condition) {
  if ([string]::IsNullOrWhiteSpace($condition)) { return $true }
  $expanded = $condition.Replace('$(Configuration)', $Configuration).Replace('$(Platform)', $Platform)
  if ($expanded -match "^\s*'([^']*)'\s*==\s*'([^']*)'\s*$") { return $Matches[1] -eq $Matches[2] }
  throw "Unsupported condition in $project : $condition"
}

# Collects a semicolon-separated ClCompile setting from every item definition
# group that applies, dropping the %(Inherited) placeholder.
function Get-ClCompileList([string]$name) {
  $values = @()
  foreach ($group in $xml.SelectNodes('//m:ItemDefinitionGroup', $ns)) {
    if (-not (Test-Condition $group.GetAttribute('Condition'))) { continue }
    $node = $group.SelectSingleNode("m:ClCompile/m:$name", $ns)
    if ($node) {
      $values += $node.InnerText -split ';' | Where-Object { $_ -and $_ -notmatch '^%\(' }
    }
  }
  $values | Select-Object -Unique
}

$includes = Get-ClCompileList 'AdditionalIncludeDirectories'
$defines  = @(Get-ClCompileList 'PreprocessorDefinitions')

# <CharacterSet>Unicode</CharacterSet> makes MSBuild add these two.
$charset = $xml.SelectSingleNode('//m:PropertyGroup/m:CharacterSet', $ns)
if ($charset -and $charset.InnerText -eq 'Unicode') { $defines += 'UNICODE', '_UNICODE' }

$sources = $xml.SelectNodes('//m:ItemGroup/m:ClCompile', $ns) | ForEach-Object { $_.GetAttribute('Include') }
if (-not $sources) { throw "No ClCompile items found in $project" }

function ConvertTo-ForwardSlash([string]$path) { $path.Replace('\', '/') }

$target  = if ($Platform -eq 'x64') { 'x86_64-pc-windows-msvc' } else { 'i686-pc-windows-msvc' }
$runtime = if ($Configuration -eq 'Debug') { '/MDd' } else { '/MD' }

# MSVC only warns about passing an interface pointer where void** is expected
# (QueryInterface-style calls in C); clang makes it an error, so turn it off.
$common = @('clang-cl', "--target=$target", '/c', '/W3', '/EHsc', $runtime,
            '-Wno-incompatible-pointer-types')
$common += $defines  | ForEach-Object { "/D$_" }
$common += $includes | ForEach-Object { '/I' + (ConvertTo-ForwardSlash (Join-Path $root $_)) }

$entries = foreach ($source in $sources) {
  $file = ConvertTo-ForwardSlash (Join-Path $root $source)
  [ordered]@{
    directory = ConvertTo-ForwardSlash $root
    file      = $file
    arguments = @($common + $file)
  }
}

$json = ConvertTo-Json -InputObject @($entries) -Depth 4
[System.IO.File]::WriteAllText($output, $json + "`n", (New-Object System.Text.UTF8Encoding($false)))

Write-Host "Wrote $(@($entries).Count) entries to $output ($Configuration|$Platform)"
