# Protected build

Run from the repository root in PowerShell on Windows with Python 3.11, Git, Visual Studio 2022 (MSVC x64), UE 4.17 UnrealPak and UAssetGUI. Use a UE4SS checkout at 17e30d5c with submodules initialized and a matching Shipping x64 UE4SS.dll.

Supply your own original AdvancedCustomizationColors 2.1 PAK with its matching SIG beside it, and the extracted Steam 1.9.0 game tree containing SAOFB/Content. Set the paths below to your local copies.

```powershell
$env:UASSETGUI = 'C:\Tools\UAssetGUI.exe'
python build_pak.py 'C:\UE_4.17\Engine\Binaries\Win64\UnrealPak.exe' 'C:\Inputs\zzAdvancedCustomizationColors_99_P.pak' 'C:\Inputs\Game'
python verify.py $env:UASSETGUI
.\build.ps1 -Protected -Ue4ssSource 'C:\RE-UE4SS' -Ue4ssDll 'C:\Game\SAOFB\Binaries\Win64\ue4ss\UE4SS.dll'
```

Stop if any step fails. Distribute only the protected ZIP in dist. Each protected build generates a new key: keep its main.dll and Colors.acc together. Never commit build outputs, keys, game assets or dumps.
