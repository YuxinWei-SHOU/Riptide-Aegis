# Building V6.8.1

Use Windows x64, Visual Studio 2022 or newer with the Desktop development with C++ workload, and the Windows SDK. Run commands from the repository root. Python 3 is needed for packaging and Python-driven checks.

```bat
build.bat
build\framework.cmd
build\wardrobe.cmd
```

Outputs are `build/Riptide.asi`, `native/plugins/CompanionParts.asi`, and `build/AegisWardrobe.asi`. The checked-in SDK export definition allows the main build to create its import library locally. SafetyHook source is included for the drivetrain audio build.

The command files use `tools/vcvars.cmd`, which uses an existing developer prompt or locates Visual Studio with `vswhere`. No author-specific Visual Studio drive is required.

## Relevant offline checks

```bat
python build\carrycheck68.py
python build\gripcheck62.py
python build\impactcheck62.py
python build\wavecheck66.py
python build\material681.py
build\motion64.cmd
build\formationcheck.cmd
build\fitcheck.cmd
build\native_test.cmd
build\validate.cmd
```

Some Python generators create their command files from `build/motion61.cmd`. That template also uses the portable environment helper.

## Packaging

```bat
python tools\package_release.py
python tools\package_release.py --use-built
```

The first command packages the checked-in ready-to-install tree. The second first stages all three freshly built plugins and the editable costume asset directory. It produces `release/Aegis-V6.8.1-full.zip`, a per-file hash list, and the archive checksum. It does not need a neighboring V6.8 checkout.

`dist/Aegis-V6.8.1` is the complete installation tree. It contains the default Riptide resource folder and all Aegis character resources. Existing personal configurations, logs, saves, the game, VODKA, and the loader binaries are excluded.

The V6.8.1 binaries were previously compiled successfully. Packaging/build helper changes in this publication checkout do not change gameplay code. See `VERIFICATION.md` for the scope of the original checks.
