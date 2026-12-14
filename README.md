# MITAB

MITAB is an open source C++ library for reading and writing MapInfo TAB (binary) and MIF/MID files. This tree is a continuation of the MapGears MITAB library. It keeps the Visual Studio 2013 / Windows XP toolset for the Win32 DLL and carries selected MapInfo fixes ported from GDAL.

The library version string is `2.0.0-dev (2008-10)` (`MITAB_VERSION_INT` `2000000` in `mitab/mitab.h`).

## Formats

- **TAB**: binary MapInfo table (`.tab`, `.map`, `.dat`, `.id`, and `.ind` when an index is present).
- **MIF/MID**: MapInfo Interchange Format. Geometry is in the `.mif` file and attributes are in the `.mid` file.

## Build

The supported Visual Studio build is `MITAB.sln` with toolset `v120_xp` (Visual Studio 2013, Windows SDK 7.1).

```
msbuild MITAB.sln /p:Configuration=Release /p:Platform=Win32
```

Use MSBuild 12.0 so the `v120_xp` toolset is the one that actually compiles the tree. The solution defines `Debug` and `Release` for `Win32` and `x64`. The configuration that this tree treats as the compatibility build is `Release|Win32`.

Outputs:

| Project | Output |
|---|---|
| `CPL.vcxproj` | static `cpl.lib` |
| `OGR.vcxproj` | static `ogr.lib` |
| `MITAB.vcxproj` | `mitab.dll` |
| `tab2tab.vcxproj`, `tabdump.vcxproj`, `ogrinfo.vcxproj`, `ogr2ogr.vcxproj` | console programs in `bin\<Platform>\<Configuration>\` |

`CMakeLists.txt` can configure the same three libraries with `-T v120_xp`. It does not build the console utilities. The runtime is the static CRT (`/MT` in Release, `/MTd` in Debug).

`Release|Win32` links with subsystem 5.01. That marks the image as compatible with the Windows XP subsystem. Running the binaries on Windows XP itself is a separate check and is not implied by a successful build on a newer Windows host.

`Release|x64` uses the same `v120_xp` toolset. The linker warning `LNK4010` means subsystem 5.01 is not valid for a 64-bit image, and the linker substitutes subsystem 6.00. An x64 build on this tree is not a Windows XP image.

## DLL and C API

`mitab/mitab_capi.h` is the public C API: 98 `mitab_c_*` functions. On Win32 they are `__stdcall`, and the export names are decorated as `_mitab_c_<name>@<bytes>`. On x64 the same declarations are used; MSVC does not decorate `__stdcall` names, so the exports are plain `mitab_c_<name>`.

The original 93 signatures, their decorated stack sizes, and their export names stay as they were. External programs bind to this C API. `CPL_DLL` in `cpl/cpl_port.h` defaults to `dllexport`, so `mitab.dll` also exports CPL and OGR symbols. Those extra exports are part of the current binary and are not an invitation to treat the C++ classes as a stable ABI.

Five read functions were added. Each returns 0 on success and -1 on failure for the envelope calls. A failure leaves the caller's output doubles unchanged. NULL handles and NULL output pointers are rejected.

| Function | Win32 export | Meaning |
|---|---|---|
| `mitab_c_get_bounds` | `_mitab_c_get_bounds@20` | Storage coordinate range. For TAB this is the +/- 1e9 window from the `.MAP` header, not the feature envelope. MIF returns -1 when bounds are not already known and is not scanned. |
| `mitab_c_get_extent` | `_mitab_c_get_extent@20` | Data envelope from a fast source only. TAB reads the object MBR in the `.MAP` header. MIF returns -1 until the file has already been preparsed (for example by `mitab_c_get_feature_count`) and does not scan features itself. |
| `mitab_c_get_feature_extent` | `_mitab_c_get_feature_extent@20` | Envelope of one nonempty geometry. `NONE` and empty geometry return -1. The call does not free the feature and does not move the dataset cache. |
| `mitab_c_read_feature_ref` | `_mitab_c_read_feature_ref@8` | Borrowed feature for one id. No clone. |
| `mitab_c_next_feature_ref` | `_mitab_c_next_feature_ref@8` | Next id plus the borrowed feature. Set `*fid = -1` before the first call. NULL means end of features or an error; at end of features `*fid` is -1. |

### Borrowed feature lifetime

`mitab_c_read_feature_ref` and `mitab_c_next_feature_ref` return the dataset's single cached feature (`GetFeatureRef`). The dataset owns that object.

- Do not modify the borrowed feature.
- Do not pass it to `mitab_c_destroy_feature`. The dataset deletes it, and destroying it here is a double free.
- The pointer stays valid only until the next `mitab_c_read_feature`, `mitab_c_read_feature_ref`, `mitab_c_next_feature_ref`, or `mitab_c_close` on the same dataset. A later read replaces the cache even when the feature id is the same.
- `mitab_c_get_field_as_string`, `mitab_c_get_text`, and `mitab_c_get_font` return pointers into that feature. Copy the bytes before the next read.
- `mitab_c_get_collection_region_ref`, `mitab_c_get_collection_polyline_ref`, and `mitab_c_get_collection_multipoint_ref` return parts owned by the collection. Do not destroy those parts. If the collection itself is borrowed, the parts expire with it.
- `mitab_c_read_feature` still returns an independent clone. The caller owns that clone and destroys it with `mitab_c_destroy_feature`. Calling it also invalidates any borrowed pointer previously returned for that dataset.
- A NULL handle, a negative feature id, or a NULL `fid` pointer returns NULL. A NULL `fid` pointer is not written.

One dataset has one live borrowed feature. Hold two features at once by cloning with `mitab_c_read_feature`.

Language bindings in `contrib/mitab.pas`, `contrib/mitab_cdecl.pas`, `contrib/mitab_dyn.pas`, and `contrib/mitab.def` declare these five functions. `contrib/mitab.vb` and `contrib/dotnet/MiApi.cs` are not updated by this addition.

## Console utilities

`tab2tab`, `ogrinfo`, `ogr2ogr`, and `tabdump` are in `MITAB.sln`. They call MITAB C++ classes. `mitab.dll` exports the stdcall C API, so the utilities do not link its import library. `MITAB.Utility.props` adds the object files already produced for the DLL, and CPL and OGR stay static libraries. Build the `MITAB` project before the utilities.

```
tab2tab <src> <dst>
ogrinfo <datasource> [layer]
ogr2ogr -f "MapInfo File" <dst> <src>
```

`tabdump` is compiled without `DEBUG`. Its `main` then prints that tabdump is available only when MITAB is compiled with `-DDEBUG`, and returns -1. `DEBUG` is not defined for the DLL: under that macro the headers declare extra virtual `Dump` methods, which changes the C++ vtable layout of the DLL.

## GDAL fixes

Fixes ported from the GDAL MapInfo driver are tracked in `docs/gdal-migration/PROGRESS.md`. The comparison with GDAL and the per-item checks are in `docs/gdal-migration/ANALYSIS.md`. A fix is `VERIFIED` only after a `Release|Win32` `v120_xp` build and the behavior check named in the analysis. Items still marked `TODO`, `BLOCKED`, or `SKIPPED` are not done.

## License

The MIT-style license is in `LICENSE` and `README.TXT`. `NOTICE` has the separate terms for `ogr/swq.c`, `ogr/swq.h`, and `cpl/cpl_recode_stub.cpp`, and lists the GDAL MapInfo commits ported into this tree. Each source file keeps its own copyright header. `contrib/dotnet/MiApi.cs`, `contrib/dotnet/MiWrapper.cs`, and `ogr/ogr_srs_esri_names.h` do not contain the `LICENSE` permission notice.
