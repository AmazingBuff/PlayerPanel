# v250 回退到 v249（`ROLLBACK`）

本文档给出从 v250 实验部署手动回退到 v249 的步骤。回退只操作安装位三件套，不删除已采集的 v250 归档、日志或判读记录。

## 备份目录

- 回退备份目录：`E:\SkyrimTools\Proj\CharacterPanel\dist\deploy-backup-20261227-v249-v250pre\`
- 该目录由**部署步骤**在安装 v250 前创建，应包含 v249 的 `CharacterPanel.dll`、`CharacterPanel.pdb`、`CharacterPanel.ini` 三件套（并保留其 SHA-256 记录）。
- 若该备份目录尚未生成或三件套不齐，**应先完成部署前备份**并确认 v249 三件套完整，再执行回退；不得用 v250 DLL/模板文件冒充 v249 备份。
- 安装位：`E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins\`

## 回退步骤

1. **确认 SkyrimSE 已完全退出**（任务管理器，或 PowerShell 以下检查必须无输出）：

   ```powershell
   Get-Process -Name SkyrimSE -ErrorAction SilentlyContinue
   ```

2. **确认备份目录三件套齐全**，并记录备份文件哈希：

   ```powershell
   $backup  = 'E:\SkyrimTools\Proj\CharacterPanel\dist\deploy-backup-20261227-v249-v250pre'
   $plugins = 'E:\SkyrimAE\mods\CharacterPanel\SKSE\Plugins'
   $names   = 'CharacterPanel.dll', 'CharacterPanel.pdb', 'CharacterPanel.ini'

   foreach ($name in $names) {
       $src = Join-Path $backup $name
       if (-not (Test-Path -LiteralPath $src -PathType Leaf)) {
           throw "Backup file missing: $src"
       }
   }
   ```

3. **将备份三件套复制回安装位**：

   ```powershell
   foreach ($name in $names) {
       Copy-Item -LiteralPath (Join-Path $backup $name) `
                 -Destination (Join-Path $plugins $name) -Force
   }
   ```

4. **核对安装位三件套 SHA-256 与备份逐文件一致**（全部 `Match=True` 即回到 v249）：

   ```powershell
   function Get-Sha256Hex {
       param([Parameter(Mandatory = $true)][string]$Path)
       $sha = [System.Security.Cryptography.SHA256]::Create()
       try {
           $stream = [System.IO.File]::OpenRead($Path)
           try {
               return ([System.BitConverter]::ToString($sha.ComputeHash($stream))).Replace('-', '')
           } finally {
               $stream.Dispose()
           }
       } finally {
           $sha.Dispose()
       }
   }

   $results = foreach ($name in $names) {
       $backupHash = Get-Sha256Hex -Path (Join-Path $backup $name)
       $installedHash = Get-Sha256Hex -Path (Join-Path $plugins $name)
       [pscustomobject]@{
           File = $name
           BackupSHA256 = $backupHash
           InstalledSHA256 = $installedHash
           Match = ($backupHash -ceq $installedHash)
       }
   }
   $results | Format-Table -AutoSize
   if (@($results | Where-Object { -not $_.Match }).Count -gt 0) {
       throw 'Rollback SHA-256 verification failed; do not launch SkyrimSE yet.'
   }
   ```

5. 三件套哈希全部一致后即已回到 v249，可再启动游戏；若任一哈希不一致，保持游戏关闭并重新复制/核对，不得忽略差异启动。已归档的 v250 日志、INI 与 verdict 文件保持原样，不覆盖、不删除。
