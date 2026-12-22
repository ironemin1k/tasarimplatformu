# Run from the repository with the Windows Release binaries. No installation or network access.
param(
    [ValidateRange(1,100000)][int]$Frames = 240,
    [ValidateRange(1,100000)][int]$Cars = 400,
    [switch]$VulkanOnly
)
$ErrorActionPreference = "Stop"
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    $out = "build/verification"
    New-Item -Path $out -ItemType Directory -Force | Out-Null
    $kit = "valtorre.vkit"
    $names = @('kama_spor','buyuk_gt','spor_sedan','uzun_burun_klasik','italyan_gt','klasik_muscle',
               'ralli_sedan','hafif_kupe','koseli_wagon','koseli_arazi','kisa_arazi','modern_spor')
    if (!$VulkanOnly) {
        ctest --test-dir build -C Release --output-on-failure
        if ($LASTEXITCODE) { throw "CTest" }
        & build/Release/roadtest.exe $kit $Cars "$out/new.csv" new 2 1234 > "$out/new.txt"
        if ($LASTEXITCODE) { throw "$out/new.csv" }
        & build/Release/roadtest.exe $kit 100 "$out/distant.csv" new 3 1234 > "$out/distant.txt"
        if ($LASTEXITCODE) { throw "$out/distant.csv" }
        & build/Release/roadtest.exe $kit 360 "$out/replay.csv" replay 2 987654321 > "$out/replay.txt"
        if ($LASTEXITCODE) { throw "$out/replay.csv" }
        & build/Release/classtest.exe $kit $out > "$out/classes.txt"
        if ($LASTEXITCODE) { throw "$out/classes.txt" }
        foreach ($name in $names) {
            & build/Release/damagetest.exe $kit 1 "$out/$name.vveh" > "$out/damage-$name.txt"
            if ($LASTEXITCODE) { throw "$out/damage-$name.txt" }
        }
        $editor = Start-Process -FilePath build/Release/AracStudyosu.exe -WindowStyle Hidden -PassThru -Wait -ArgumentList "--bench $Frames --size 1600 900 --design 1" -RedirectStandardOutput "$out/editor.txt" -RedirectStandardError "$out/editor.err"
        if ($editor.ExitCode) { throw "$out/editor.err" }
    }
    foreach ($name in $names) {
        $recipe = if ($VulkanOnly) { "docs/qa/recipes/$name.vveh" } else { "$out/$name.vveh" }
        & build/Release/vulkan_sample.exe $kit $recipe "$out/vk-$name.png" 1 $Frames > "$out/vk-$name.txt"
        if ($LASTEXITCODE) { throw "$out/vk-$name.txt" }
        Get-Content "$out/vk-$name.txt"
        # Include four break events even if the camera orbit uses fewer frames.
        & build/Release/vulkan_sample.exe $kit $recipe "$out/impact-$name.png" 1 240 24 impact > "$out/impact-$name.txt"
        if ($LASTEXITCODE) { throw "$out/impact-$name.txt" }
        Get-Content "$out/impact-$name.txt"
        if ($name -eq 'spor_sedan') {
            & build/Release/vulkan_sample.exe $kit $recipe "$out/intact.png" 1 240 24 intact > "$out/intact.txt"
            if ($LASTEXITCODE) { throw "$out/intact.txt" }
        }
    }
    foreach ($lod in 3,2) {
        & build/Release/vulkan_sample.exe $kit fleet "$out/fleet$lod.png" $lod 360 > "$out/fleet$lod.txt"
        if ($LASTEXITCODE) { throw "$out/fleet$lod.txt" }
        Get-Content "$out/fleet$lod.txt"
    }
} finally {
    Pop-Location
}
