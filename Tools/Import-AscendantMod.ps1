param([Alias('ZipPath')][string]$ArchivePath,[string]$GameRoot=(Join-Path $PSScriptRoot 'ZEQ2'),[switch]$ValidateOnly,[string]$ResultPath,[switch]$Preview)
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.IO.Compression,System.IO.Compression.FileSystem,System.Drawing
$interactive = !$ArchivePath
$language=[Globalization.CultureInfo]::CurrentUICulture.TwoLetterISOLanguageName
$spanish=$language -eq 'es'
$portuguese=$language -eq 'pt'
function Complete-Import([string]$status,[string]$detail='') {
    if($ResultPath){
        $detail=($detail -replace '[\x00-\x1f]+',' ').Trim()
        if($detail.Length -gt 430){$detail=$detail.Substring(0,430)}
        [IO.File]::WriteAllText($ResultPath,"$status" + [Environment]::NewLine + $detail,[Text.Encoding]::GetEncoding(1252))
    } elseif($interactive -and $status -ne 'cancelled') {
        [Windows.Forms.MessageBox]::Show($detail,'Ascendant Mods')|Out-Null
    }
}
if ($interactive) {
    Add-Type -AssemblyName System.Windows.Forms
    $picker = New-Object Windows.Forms.OpenFileDialog
    $picker.Filter = 'ZIP / RAR (*.zip;*.rar)|*.zip;*.rar|ZIP (*.zip)|*.zip|RAR (*.rar)|*.rar'
    try { if ($picker.ShowDialog() -ne 'OK') { Complete-Import 'cancelled'; return }; $ArchivePath=$picker.FileName }
    finally { $picker.Dispose() }
}
$GameRoot=(Resolve-Path -LiteralPath $GameRoot).Path
$rootPattern='(?:^|/)(players|maps|scripts|skills|textures|models|sounds?|effects|levelshots)/'
$extensions=@('.iqm','.md3','.bsp','.skin','.shader','.phys','.grfx','.cfg','.arena','.png','.jpg','.jpeg','.tga','.webp','.bmp','.dds','.wav','.ogg','.psys')
function Read-EntryText($entry) {
    if ($entry.Length -gt 2MB) { throw "Text resource too large: $($entry.FullName)" }
    $reader=New-Object IO.StreamReader($entry.Open())
    try { $reader.ReadToEnd() } finally { $reader.Dispose() }
}
function Check-Header($entry,$extension) {
    $stream=$entry.Open()
    try {
        $reader=New-Object IO.BinaryReader($stream)
        switch($extension) {
            '.bsp' { if($entry.Length -lt 144 -or [Text.Encoding]::ASCII.GetString($reader.ReadBytes(4)) -ne 'IBSP' -or $reader.ReadInt32() -ne 46){throw 'Invalid BSP'} }
            '.md3' { if($entry.Length -lt 108 -or [Text.Encoding]::ASCII.GetString($reader.ReadBytes(4)) -ne 'IDP3' -or $reader.ReadInt32() -ne 15){throw 'Invalid MD3'} }
            '.iqm' { if($entry.Length -lt 124 -or [Text.Encoding]::ASCII.GetString($reader.ReadBytes(15)) -ne 'INTERQUAKEMODEL' -or $reader.ReadByte() -ne 0 -or $reader.ReadInt32() -ne 2 -or $reader.ReadUInt32() -ne $entry.Length){throw 'Invalid IQM'} }
        }
    } finally { $stream.Dispose() }
}
function Read-TgaPortrait($stream) {
    if(!('AscendantTga' -as [type])){
        Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @"
using System;
using System.Drawing;
using System.Drawing.Imaging;
using System.IO;
using System.Runtime.InteropServices;
public static class AscendantTga {
    public static Bitmap Decode(Stream stream) {
        using (var input = new BinaryReader(stream)) {
            int id = input.ReadByte(), palette = input.ReadByte(), format = input.ReadByte();
            if (input.ReadBytes(9).Length != 9) throw new EndOfStreamException();
            int width = input.ReadUInt16(), height = input.ReadUInt16();
            int depth = input.ReadByte(), flags = input.ReadByte();
            if (palette != 0 || (format != 2 && format != 10) || (depth != 24 && depth != 32)
                || width < 1 || height < 1 || width > 2048 || height > 2048)
                throw new InvalidDataException("Unsupported TGA portrait");
            if (input.ReadBytes(id).Length != id) throw new EndOfStreamException();
            var pixels = new byte[width * height * 4];
            int index = 0, count = width * height;
            int color = 0;
            while (index < count) {
                int packet = format == 10 ? input.ReadByte() : 0;
                int length = (packet & 127) + 1;
                bool repeat = (packet & 128) != 0;
                if (index + length > count) throw new InvalidDataException("Invalid TGA packet length");
                for (int i = 0; i < length; i++, index++) {
                    if (!repeat || i == 0) {
                        color = input.ReadByte() | input.ReadByte() << 8 | input.ReadByte() << 16;
                        int alpha = depth == 32 ? input.ReadByte() : 255;
                        color |= ((flags & 15) != 0 ? alpha : 255) << 24;
                    }
                    int x = index % width, y = index / width;
                    if ((flags & 16) != 0) x = width - 1 - x;
                    if ((flags & 32) == 0) y = height - 1 - y;
                    int dest = (y * width + x) * 4;
                    for (int channel = 0; channel < 4; channel++)
                        pixels[dest + channel] = (byte)(color >> (channel * 8));
                }
            }
            var bitmap = new Bitmap(width, height, PixelFormat.Format32bppArgb);
            var data = bitmap.LockBits(new Rectangle(0, 0, width, height), ImageLockMode.WriteOnly, bitmap.PixelFormat);
            try { Marshal.Copy(pixels, 0, data.Scan0, pixels.Length); }
            finally { bitmap.UnlockBits(data); }
            return bitmap;
        }
    }
}
"@
    }
    [AscendantTga]::Decode($stream)
}
function Get-FramedPortrait($entry) {
    $input=$entry.Open()
    $picture=$null; $frame=$null; $canvas=$null; $graphics=$null; $rounded=$null; $memory=$null
    try {
        $picture=if($entry.Name -like '*.tga'){Read-TgaPortrait $input}else{[Drawing.Image]::FromStream($input)}
        if($picture.Width -gt 2048 -or $picture.Height -gt 2048){throw "Portrait too large: $($entry.FullName)"}
        $frame=[Drawing.Image]::FromFile((Join-Path $GameRoot 'interface/ascendant/portrait-frame.png'))
        $canvas=New-Object Drawing.Bitmap 256,256
        $graphics=[Drawing.Graphics]::FromImage($canvas)
        $graphics.SmoothingMode='AntiAlias'
        $graphics.InterpolationMode='HighQualityBicubic'
        $rounded=New-Object Drawing.Drawing2D.GraphicsPath
        $rounded.AddArc(1,1,56,56,180,90); $rounded.AddArc(198,1,56,56,270,90)
        $rounded.AddArc(198,198,56,56,0,90); $rounded.AddArc(1,198,56,56,90,90)
        $rounded.CloseFigure()
        $graphics.SetClip($rounded)
        $graphics.FillRectangle([Drawing.Brushes]::MidnightBlue,0,0,256,256)
        $side=[int]([Math]::Min($picture.Width,$picture.Height)*0.82)
        if($side -lt 1){throw "Invalid portrait dimensions"}
        $source=New-Object Drawing.Rectangle ([int](($picture.Width-$side)/2)),([int](($picture.Height-$side)*0.38)),$side,$side
        $graphics.DrawImage($picture,(New-Object Drawing.Rectangle 10,10,236,236),$source,[Drawing.GraphicsUnit]::Pixel)
        $graphics.DrawImage($frame,0,0,256,256)
        $memory=New-Object IO.MemoryStream
        $canvas.Save($memory,[Drawing.Imaging.ImageFormat]::Png)
        return ,$memory.ToArray()
    } finally {
        foreach($object in @($memory,$rounded,$graphics,$canvas,$frame,$picture,$input)){if($object){$object.Dispose()}}
    }
}
function Convert-RarWithTar([string]$source,[string]$destination) {
    $tar=Join-Path ([Environment]::SystemDirectory) 'tar.exe'
    if(!(Test-Path -LiteralPath $tar -PathType Leaf)){
        throw $(if($spanish){'Esta version de Windows no incluye el lector RAR. Usa un ZIP.'}
          elseif($portuguese){'Esta versao do Windows nao inclui o leitor RAR. Use um ZIP.'}
          else{'This version of Windows lacks the RAR reader. Use a ZIP.'})
    }

    # Store rather than compress: the streamed byte count bounds decompression
    # before the usual ZIP checks run. No archive paths are extracted to disk.
    $start=New-Object Diagnostics.ProcessStartInfo
    $start.FileName=$tar
    $start.Arguments='--format zip --options zip:compression=store -cf - "@'+$source+'"'
    $start.UseShellExecute=$false
    $start.CreateNoWindow=$true
    $start.RedirectStandardInput=$true
    $start.RedirectStandardOutput=$true
    $start.RedirectStandardError=$true
    $process=[Diagnostics.Process]::Start($start)
    try {
        $process.StandardInput.Close()
        $diagnostic=$process.StandardError.ReadToEndAsync()
        $output=[IO.File]::Open($destination,[IO.FileMode]::Truncate)
        try {
            $stream=$process.StandardOutput.BaseStream
            $buffer=New-Object byte[] 65536
            $written=0L
            while(($read=$stream.Read($buffer,0,$buffer.Length)) -gt 0){
                $written+=$read
                if($written -gt (1GB+16MB)){
                    throw $(if($spanish){'El RAR excede el limite de 1 GB descomprimido.'}
                      elseif($portuguese){'O RAR excede o limite de 1 GB descompactado.'}
                      else{'The RAR exceeds the 1 GB uncompressed limit.'})
                }
                $output.Write($buffer,0,$read)
            }
        } finally {$output.Dispose()}
        $process.WaitForExit()
        if($process.ExitCode -ne 0){
            $message=if($spanish){'No se pudo leer el RAR. Comprueba que esta completo y sin contrasena.'}
              elseif($portuguese){'Nao foi possivel ler o RAR. Verifique se esta completo e sem senha.'}
              else{'Could not read the RAR. Check that the archive is complete and has no password.'}
            throw ($message+[Environment]::NewLine+$diagnostic.Result.Trim())
        }
    } finally {
        if(!$process.HasExited){$process.Kill();$process.WaitForExit()}
        $process.Dispose()
    }
}
function Convert-RarWithUnrar([string]$source,[string]$destination,[string]$unrar) {
    $names=@(& $unrar lb -p- -c- -@ -- $source)
    if($LASTEXITCODE -ne 0){throw "UnRAR could not list the archive (code $LASTEXITCODE)."}
    if($names.Count -gt 10000){throw 'Too many RAR entries'}
    $zip=[IO.Compression.ZipFile]::Open($destination,[IO.Compression.ZipArchiveMode]::Create)
    $paths=@{}
    $total=0L
    $buffer=New-Object byte[] 65536
    try {
        foreach($name in $names){
            $path=$name.Replace('\','/')
            if($path.StartsWith('/') -or $path -match '[:\x00-\x1f]|(?:^|/)\.{1,2}(?:/|$)'){throw "Unsafe RAR path: $name"}
            if($path.EndsWith('/') -or $path.StartsWith('__MACOSX/')){continue}
            if($path -notmatch $rootPattern -or [IO.Path]::GetExtension($path) -notin $extensions){continue}
            if($name -match '["*?]'){throw "Unsupported RAR entry: $name"}
            if($paths.ContainsKey($path)){throw "Duplicate RAR entry: $name"}
            $paths[$path]=$true
            $start=New-Object Diagnostics.ProcessStartInfo
            $start.FileName=$unrar
            $start.Arguments='p -inul -p- -@ -- "'+$source+'" "'+$name+'"'
            $start.UseShellExecute=$false
            $start.CreateNoWindow=$true
            $start.RedirectStandardOutput=$true
            $start.RedirectStandardInput=$true
            $reader=[Diagnostics.Process]::Start($start)
            try {
                $reader.StandardInput.Close()
                $output=$zip.CreateEntry($path,[IO.Compression.CompressionLevel]::NoCompression).Open()
                try {
                    $length=0L
                    while(($read=$reader.StandardOutput.BaseStream.Read($buffer,0,$buffer.Length)) -gt 0){
                        $length+=$read
                        $total+=$read
                        if($length -gt 128MB -or $total -gt 1GB){throw "RAR size limit exceeded: $name"}
                        $output.Write($buffer,0,$read)
                    }
                } finally {$output.Dispose()}
                $reader.WaitForExit()
                if($reader.ExitCode -ne 0){throw "UnRAR could not read $name (code $($reader.ExitCode))."}
            } finally {
                if(!$reader.HasExited){$reader.Kill();$reader.WaitForExit()}
                $reader.Dispose()
            }
        }
    } finally {$zip.Dispose()}
}

function Convert-RarToZip([string]$source,[string]$destination) {
    $inputStream=[IO.File]::OpenRead($source)
    try {
        $signature=New-Object byte[] 8
        $read=$inputStream.Read($signature,0,$signature.Length)
        if($read -lt 8 -or [BitConverter]::ToString($signature) -notmatch '^52-61-72-21-1A-07-(00-|01-00$)'){
            throw $(if($spanish){'El archivo no es un RAR valido.'}
              elseif($portuguese){'O arquivo nao e um RAR valido.'}
              else{'The file is not a valid RAR archive.'})
        }
    } finally {$inputStream.Dispose()}

    try {Convert-RarWithTar $source $destination}
    catch {
        $unrar=@($env:ProgramW6432,$env:ProgramFiles,[Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) |
            Where-Object {$_} | ForEach-Object {Join-Path $_ 'WinRAR/UnRAR.exe'} |
            Where-Object {Test-Path -LiteralPath $_ -PathType Leaf} | Select-Object -First 1
        if(!$unrar){
            if($_.Exception.Message -match 'tar\.exe:\s*\(null\)'){
                throw $(if($spanish){'El lector de Windows no pudo descomprimir este RAR. Abre un ZIP o usa WinRAR para leer el RAR.'}
                  elseif($portuguese){'O leitor do Windows nao conseguiu descompactar este RAR. Abra um ZIP ou use o WinRAR.'}
                  else{'The Windows reader could not extract this RAR. Open a ZIP or use WinRAR for this RAR.'})
            }
            throw
        }
        # The Windows reader can list some RARs whose data it cannot convert.
        # Copy file streams through UnRAR without extracting filesystem paths.
        [IO.File]::Delete($destination)
        Convert-RarWithUnrar $source $destination $unrar
    }
}
$archive=$null
$stage=$null
$converted=$null
$importLock=$null
try {
    $source=(Resolve-Path -LiteralPath $ArchivePath).Path
    if([IO.Path]::GetExtension($source) -ieq '.rar'){
        $converted=[IO.Path]::GetTempFileName()
        Convert-RarToZip $source $converted
        $source=$converted
    }
    $archive=[IO.Compression.ZipFile]::OpenRead($source)
    if($archive.Entries.Count -gt 10000){throw 'Too many ZIP entries'}
    $files=@{}
    $total=0L
    foreach($entry in $archive.Entries) {
        $name=$entry.FullName.Replace('\','/')
        if($name.StartsWith('/') -or $name -match '[:\x00-\x1f]|(?:^|/)\.{1,2}(?:/|$)'){throw "Unsafe ZIP path: $name"}
        if($name.EndsWith('/') -or $name.StartsWith('__MACOSX/')){continue}
        $match=[regex]::Match($name,$rootPattern,'IgnoreCase')
        if(!$match.Success){continue}
        $path=$name.Substring($match.Index).TrimStart('/')
        $ext=[IO.Path]::GetExtension($path).ToLowerInvariant()
        if($ext -notin $extensions){continue}
        if($path -match '[^A-Za-z0-9_./() \-]' -or $path.Length -ge 64 -or $path -match '(?:^|/)[^/]*[. ](?:/|$)'){throw "Unsupported game path: $path"}
        if($files.ContainsKey($path)){throw "Duplicate resource: $path"}
        if($entry.Length -gt 128MB){throw "Resource too large: $path"}
        $total+=$entry.Length
        if($total -gt 1GB){throw 'Pack exceeds 1 GB uncompressed'}
        $files[$path]=$entry
    }
    if(!($files.Keys | Where-Object {$_ -match '^players/[^/]+/|^maps/[^/]+\.bsp$'} | Select-Object -First 1)){
        throw 'No players/ or maps/*.bsp found'
    }
    $importLock=[IO.File]::Open((Join-Path $GameRoot '.asc-mod-import.lock'),[IO.FileMode]::OpenOrCreate,[IO.FileAccess]::ReadWrite,[IO.FileShare]::None)
    $installed=@{}
    foreach($path in $files.Keys) {
        if(Test-Path -LiteralPath (Join-Path $GameRoot $path)){ $installed[$path]=$true }
    }
    $shaders=@{}
    function Add-Shaders([string]$body) {
        foreach($m in [regex]::Matches($body,'(?m)^\s*([a-zA-Z0-9_./()\-]+)\s*(?:\{|[\r\n]+\s*\{)')){
            $shaders[$m.Groups[1].Value]=$true
        }
    }
    $pakFiles=Get-ChildItem -LiteralPath $GameRoot -Filter '*.pk3' -File
    foreach($pak in $pakFiles) {
        if(!$pak.Length){continue}
        $existing=[IO.Compression.ZipFile]::OpenRead($pak.FullName)
        try {
            foreach($item in $existing.Entries) {
                $installed[$item.FullName]=$true
                if($item.FullName -like 'scripts/*.shader' -and $item.Length -le 2MB){Add-Shaders (Read-EntryText $item)}
            }
        }
        finally { $existing.Dispose() }
    }
    function Is-Installed([string]$path) {
        $installed.ContainsKey($path) -or (Test-Path -LiteralPath (Join-Path $GameRoot $path))
    }
    $portraitPattern='^players/.*/(?:icon|icon_[^/]+)\.(png|jpe?g|tga|bmp)$'
    # Leave the default portraits loose. A packed thumbnail would mask the
    # capture made from the installed model on this and future refreshes.
    $autoPortraits=@{}
    foreach($path in @($files.Keys)){
        if($path -match '^players/([a-zA-Z0-9_-]{1,53})/tier1/default\.skin$'){
            $name=$Matches[1]
            if($name -ne 'ascendant_template' -and ($files.ContainsKey("players/$name/animation.cfg") -or (Is-Installed "players/$name/animation.cfg"))){
                $autoPortraits[$name]=$true
            }
        }
    }
    foreach($path in @($files.Keys)){
        if($path -match '^players/([^/]+)/(?:icon_default|tier([1-8])/icon)\.(png|jpe?g|tga|bmp|webp|dds)$'){
            $name=$Matches[1]
            $tier=if($Matches[2]){$Matches[2]}else{'1'}
            if($autoPortraits[$name] -and ($files.ContainsKey("players/$name/tier$tier/tier.cfg") -or (Is-Installed "players/$name/tier$tier/tier.cfg"))){
                $files.Remove($path)
            }
        }
    }
    $skipped=0
    foreach($path in @($files.Keys)){
        if((Is-Installed $path) -or ($path -match $portraitPattern -and (Is-Installed ([IO.Path]::ChangeExtension($path,'.png'))))){
            $files.Remove($path)
            $skipped++
        }
    }
    if(!$files.Count){
        $message=if($spanish){'El pack ya esta instalado. No hay archivos nuevos.'}
          elseif($portuguese){'O pacote ja esta instalado. Nenhum arquivo novo.'}
          else{'This pack is already installed. No new files.'}
        if($interactive -or $ResultPath){Complete-Import 'unchanged' $message}else{$message}
        return
    }
    $players=@($files.Keys | Where-Object {$_ -match '^players/[^/]+/'} | ForEach-Object {($_ -split '/')[1]} | Sort-Object -Unique)
    $maps=@($files.Keys | Where-Object {$_ -match '^maps/[^/]+\.bsp$'} | Sort-Object)
    foreach($path in $files.Keys){
        $ext=[IO.Path]::GetExtension($path).ToLowerInvariant()
        if($ext -in '.iqm','.md3','.bsp'){Check-Header $files[$path] $ext}
    }
    foreach($key in $files.Keys){ if($key -like 'scripts/*.shader'){Add-Shaders (Read-EntryText $files[$key])} }
    $shaderFolder=Join-Path $GameRoot 'scripts'
    if(Test-Path $shaderFolder){foreach($shader in Get-ChildItem $shaderFolder -Filter '*.shader' -File){Add-Shaders ([IO.File]::ReadAllText($shader.FullName))}}
    function Has-Resource([string]$path) {
        foreach($suffix in @('','.png','.jpg','.jpeg','.tga','.bmp','.dds')){
            $key=$path+$suffix
            if($files.ContainsKey($key) -or $installed.ContainsKey($key) -or (Test-Path -LiteralPath (Join-Path $GameRoot $key) -PathType Leaf)){return $true}
        }
        return $false
    }
    foreach($key in $files.Keys | Where-Object {$_ -like 'scripts/*.shader'}) {
        foreach($match in [regex]::Matches((Read-EntryText $files[$key]), '(?im)^\s*(?:map|clampmap)\s+([^\s{}]+)')) {
            $texture=$match.Groups[1].Value.Trim('"').Replace('\','/')
            if(!$texture.StartsWith('$') -and !$texture.StartsWith('*') -and !(Has-Resource $texture)){
                throw "Missing texture: $texture ($key)"
            }
        }
    }
    foreach($player in $players) {
        $prefix="players/$player/"
        $modelKeys=@($files.Keys | Where-Object { $_.StartsWith($prefix,[StringComparison]::OrdinalIgnoreCase) })
        $body=@('tier1/body.iqm','tier1/lower.md3','tier1/upper.md3','tier1/head.md3','animation.cfg') |
            ForEach-Object {$modelKeys -contains ($prefix+$_) -or (Is-Installed ($prefix+$_))}
        if(!$body[0] -and !($body[1] -and $body[2] -and $body[3])){throw "Missing tier1 IQM or full MD3 set: $player"}
        if(!$body[4]){throw "Missing animation.cfg: $player"}
        foreach($key in $modelKeys | Where-Object {$_ -like '*.skin'}) {
            foreach($line in ((Read-EntryText $files[$key]) -split '\r?\n')) {
                if($line -match '^\s*(?!tag_)[^,/]+,\s*([^\s,]+)'){
                    $material=$Matches[1].Replace('\','/')
                    if($material -ne '*off' -and !$shaders.ContainsKey($material) -and !(Has-Resource $material)){
                        throw "Missing shader or texture: $material ($key)"
                    }
                }
            }
        }
    }
    $arenaMetadata=@{}
    $arenaContent=($files.Keys | Where-Object {$_ -like 'maps/*.arena'} |
        ForEach-Object {Read-EntryText $files[$_]}) -join [Environment]::NewLine
    foreach($map in $maps){
        $id=[IO.Path]::GetFileNameWithoutExtension($map)
        if($id -notmatch '^[A-Za-z0-9_\-]+$'){throw "Unsupported map name: $id"}
        $arenaPath="maps/$id.arena"
        if(!$files.ContainsKey($arenaPath) -and $arenaContent -notmatch ('(?im)\bmap\s+"?'+[regex]::Escape($id)+'(?:"|\s|\}|$)')){
            if(Is-Installed $arenaPath){continue}
            $arenaMetadata[$arenaPath]="{ map $id longname $id type free }"
        }
    }
    $counts=if($spanish){"Archivos nuevos: $($files.Count). Existentes conservados: $skipped."}
      elseif($portuguese){"Arquivos novos: $($files.Count). Existentes preservados: $skipped."}
      else{"New files: $($files.Count). Existing files kept: $skipped."}
    $summary="Characters: " + ($players -join ', ') + [Environment]::NewLine +
        "Maps: " + ($maps -join ', ') + [Environment]::NewLine + $counts
    $portraits=@{}
    foreach($key in ($files.Keys | Where-Object {$_ -match $portraitPattern} | Sort-Object)){
        $png=[IO.Path]::ChangeExtension($key,'.png').Replace('\\','/')
        if(!$portraits.ContainsKey($png)){
            try {$portraits[$png]=Get-FramedPortrait $files[$key]}
            catch {Write-Verbose "Using automatic portrait for $key. $($_.Exception.Message)"}
        }
    }
    foreach($player in $players){
        if($autoPortraits[$player] -and ($files.ContainsKey("players/$player/tier1/tier.cfg") -or (Is-Installed "players/$player/tier1/tier.cfg"))){continue}
        # Preserve legacy packs without a renderable default tier.
        $roster="players/$player/icon_default.png"
        $baseTier="players/$player/tier1/icon.png"
        if(!$portraits.ContainsKey($roster) -and !(Is-Installed $roster)){
            $portraits[$roster]=if($portraits.ContainsKey($baseTier)){$portraits[$baseTier]}
                else{[IO.File]::ReadAllBytes((Join-Path $GameRoot 'interface/ascendant/portrait-frame.png'))}
        }
        if(!$portraits.ContainsKey($baseTier) -and !(Is-Installed $baseTier)){
            $portraits[$baseTier]=if($portraits.ContainsKey($roster)){$portraits[$roster]}
                else{[IO.File]::ReadAllBytes((Join-Path $GameRoot 'interface/ascendant/portrait-frame.png'))}
        }
    }
    if($ValidateOnly){$summary;return}
    $stage=Join-Path $GameRoot ([Guid]::NewGuid().ToString()+'.tmp')
    $writer=[IO.Compression.ZipFile]::Open($stage,[IO.Compression.ZipArchiveMode]::Create)
    try {
        foreach($player in $players){ [void]$writer.CreateEntry("players/$player/") }
        foreach($key in ($files.Keys | Sort-Object)) {
            if($key -match $portraitPattern){continue}
            $outEntry=$writer.CreateEntry($key,[IO.Compression.CompressionLevel]::Optimal)
            $input=$files[$key].Open()
            try {
                $output=$outEntry.Open()
                try {
                    $buffer=New-Object byte[] 65536
                    $remaining=$files[$key].Length
                    while(($read=$input.Read($buffer,0,$buffer.Length)) -gt 0){
                        $remaining-=$read
                        if($remaining -lt 0){throw "ZIP length mismatch: $key"}
                        $output.Write($buffer,0,$read)
                    }
                    if($remaining -ne 0){throw "Truncated ZIP entry: $key"}
                } finally {$output.Dispose()}
            }
            finally {$input.Dispose()}
        }
        foreach($key in ($arenaMetadata.Keys | Sort-Object)){
            $text=New-Object IO.StreamWriter($writer.CreateEntry($key).Open())
            try {$text.WriteLine($arenaMetadata[$key])}finally{$text.Dispose()}
        }
        foreach($key in ($portraits.Keys | Sort-Object)){
            $stream=$writer.CreateEntry($key).Open()
            try {$stream.Write($portraits[$key],0,$portraits[$key].Length)}finally{$stream.Dispose()}
        }
    } finally {$writer.Dispose()}
    if($interactive -and $Preview){
        $dialog=New-Object Windows.Forms.Form
        $dialog.Text='Ascendant Mods'; $dialog.Width=620; $dialog.Height=460
        $dialog.StartPosition='CenterScreen'
        $preview=New-Object Windows.Forms.PictureBox
        $preview.SetBounds(365,18,220,220); $preview.SizeMode='Zoom'
        $list=New-Object Windows.Forms.ListBox; $list.SetBounds(18,18,325,225)
        $list.Items.AddRange([object[]]@($portraits.Keys | Sort-Object))
        $list.Add_SelectedIndexChanged({
            if($preview.Image){$preview.Image.Dispose();$preview.Image=$null}
            if($list.SelectedItem){
                $data=New-Object IO.MemoryStream (,$portraits[[string]$list.SelectedItem])
                try {$image=[Drawing.Image]::FromStream($data);try {$preview.Image=New-Object Drawing.Bitmap $image}finally{$image.Dispose()}}finally{$data.Dispose()}
            }
        })
        $info=New-Object Windows.Forms.TextBox
        $info.SetBounds(18,253,565,105);$info.Multiline=$true;$info.ReadOnly=$true
        $info.ScrollBars='Vertical';$info.Text=$summary
        $install=New-Object Windows.Forms.Button
        $install.Text=if($spanish){'Instalar'}else{'Install'};$install.DialogResult='OK';$install.SetBounds(460,372,125,33)
        $cancel=New-Object Windows.Forms.Button
        $cancel.Text=if($spanish){'Cancelar'}else{'Cancel'};$cancel.DialogResult='Cancel';$cancel.SetBounds(322,372,125,33)
        $viewer=New-Object Windows.Forms.Button
        $viewer.Text=if($spanish){'Vista 3D'}else{'3D Preview'}
        $viewer.SetBounds(18,372,130,33)
        $engine=Join-Path (Split-Path -Parent $GameRoot) 'ZEQ2-Ascendant.exe'
        $viewer.Enabled=$players.Count -gt 0 -and (Test-Path -LiteralPath $engine -PathType Leaf)
        $viewer.Add_Click({
            $character=$players[0]
            if($list.SelectedItem){$character=([string]$list.SelectedItem -split '/')[1]}
            $previewBase=[IO.Path]::GetFullPath([IO.Path]::GetTempPath())
            $previewRoot=[IO.Path]::GetFullPath((Join-Path $previewBase ('AscendantModPreview-'+[Guid]::NewGuid().ToString('N'))))
            if((Split-Path -Parent $previewRoot).TrimEnd('\') -ne $previewBase.TrimEnd('\')){return}
            try {
                $previewGame=New-Item -ItemType Directory -Path (Join-Path $previewRoot 'ZEQ2') -Force
                Copy-Item -LiteralPath $stage -Destination (Join-Path $previewGame.FullName 'asc_mod_preview.pk3')
                $argsLine='+set fs_homepath "'+$previewRoot+'" +set r_fullscreen 0 +set developer 1 +set s_musicvolume 0 +set model "'+$character+'/default" +ui_mr_review character'
                Start-Process -FilePath $engine -WorkingDirectory (Split-Path -Parent $GameRoot) -ArgumentList $argsLine -Wait
            } catch {
                if($ResultPath){$info.AppendText([Environment]::NewLine+$_.Exception.Message)}else{[Windows.Forms.MessageBox]::Show($_.Exception.Message,'Ascendant Mods')|Out-Null}
            } finally {
                if(Test-Path -LiteralPath $previewRoot){Remove-Item -LiteralPath $previewRoot -Recurse -Force}
            }
        })
        $dialog.Controls.AddRange(@($list,$preview,$info,$install,$cancel,$viewer))
        $dialog.AcceptButton=$install;$dialog.CancelButton=$cancel
        if($list.Items.Count){$list.SelectedIndex=0}
        try {if($dialog.ShowDialog() -ne 'OK'){Complete-Import 'cancelled';return}}
        finally {if($preview.Image){$preview.Image.Dispose()};$dialog.Dispose()}
    }
    $digest=[Security.Cryptography.SHA256]::Create()
    $content=[IO.File]::OpenRead($stage)
    try {$hash=[BitConverter]::ToString($digest.ComputeHash($content),0,8).Replace('-','').ToLowerInvariant()}
    finally {$content.Dispose();$digest.Dispose()}
    $destination=Join-Path $GameRoot "asc_mod_$hash.pk3"
    [IO.File]::Move($stage,$destination)
    if($ResultPath){Complete-Import 'installed' (($players + ($maps | ForEach-Object {[IO.Path]::GetFileNameWithoutExtension($_)})) -join ', ')}
    elseif($interactive){Complete-Import 'installed' 'Installed. Restart Ascendant to load the pack.'}
    else {$destination}
} catch {
    if(!$interactive -and !$ResultPath){throw}
    Complete-Import 'failed' $_.Exception.Message
} finally {
    if($archive){$archive.Dispose()}
    if($converted){Remove-Item -LiteralPath $converted -Force}
    if($stage -and (Test-Path -LiteralPath $stage)){Remove-Item -LiteralPath $stage}
    if($importLock){$importLock.Dispose()}
}

