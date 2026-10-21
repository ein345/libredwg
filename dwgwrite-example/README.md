# Writing a DWG file with LibreDWG

A minimal, complete example of **creating a DWG from scratch** with the
LibreDWG C API: a new R_2000 document, a new layer, four entities
(LINE, CIRCLE, LWPOLYLINE, TEXT) on that layer, then `dwg_write_file()` to
encode it and `dwg_read_file()` to read it back and check the result.

```
dwgwrite_example.c     create a DWG from scratch
dwgrewrite_example.c   read a DWG and write it out as a new DWG
CMakeLists.txt         builds both against an existing libredwg
build.ps1              one-shot: builds libredwg if needed, then the examples, then runs them
check-autocad.ps1      optional: opens a DWG in AutoCAD and runs AUDIT (needs AutoCAD)
```

## Quick start (Windows / MSVC)

```powershell
powershell -ExecutionPolicy Bypass -File build.ps1
```

That configures and builds libredwg in `<libredwg source>/.build-ninja`
(only if it is not built yet), builds both examples, runs the writer to create
`build/example.dwg`, rewrites `build/example_src.dwg` into
`build/example_dst.dwg` (put your own drawing there; without it the file the
writer just made is rewritten), and checks both results with `dwgread`.

`-Clean` removes only the CMake/Ninja artefacts of this example — the `.dwg`
files in `build/` are kept, so your `example_src.dwg` is safe.

If AutoCAD is installed, this checks that it opens without the repair dialog:

```powershell
powershell -ExecutionPolicy Bypass -File check-autocad.ps1
```

Options:

| Option              | Meaning                                              |
| ------------------- | ---------------------------------------------------- |
| `-RebuildLibredwg`  | reconfigure and rebuild libredwg first               |
| `-Clean`            | delete this example's `build/` dir first             |
| `-LibreDwgRoot DIR` | use/create another libredwg build dir or prefix      |
| `-OutFile NAME`     | name of the DWG to write (default `example.dwg`)     |

Needs Visual Studio 2022 with the C++ tools, CMake, and Ninja (the Ninja
shipped inside Visual Studio is found automatically).

## Build it by hand

```powershell
# 1. libredwg itself (from the repository root), write support is on by default
cmake -S . -B .build-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build .build-ninja --target libredwg dwgread

# 2. the example
cmake -S dwgwrite-example -B dwgwrite-example/build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build dwgwrite-example/build

# 3. run it
cd dwgwrite-example/build
./dwgwrite_example.exe example.dwg
```

On Unix (Autotools), build and install libredwg as usual, then:

```sh
cmake -S dwgwrite-example -B dwgwrite-example/build -DCMAKE_BUILD_TYPE=Release \
      -DLIBREDWG_ROOT=/usr/local
cmake --build dwgwrite-example/build
```

`LIBREDWG_ROOT` is either an installed prefix (`include/dwg.h`,
`lib/libredwg.*`) or a CMake build dir of the libredwg source tree
(`libredwg.lib` + `libredwg.dll`, or `Debug/`, `Release/`).

Expected output:

```
wrote example.dwg: r2000, 38 objects, 97 objects refs
read back example.dwg: r2000, 38 objects, 2 layers
  entity BLOCK      layer 0          color 256
  entity ENDBLK     layer 0          color 256
  entity BLOCK      layer 0          color 256
  entity ENDBLK     layer 0          color 256
  entity LINE       layer EXAMPLE    color 1
  entity CIRCLE     layer EXAMPLE    color 3
  entity LWPOLYLINE layer EXAMPLE    color 5
  entity TEXT       layer EXAMPLE    color 256
ok: 8 entities, 4 of them on layer EXAMPLE
```

## What the code shows

| Call                       | Purpose                                             |
| -------------------------- | --------------------------------------------------- |
| `dwg_new_Document()`       | a new empty drawing: header, all tables, model and paper space |
| `dwg_add_LAYER()`          | a new layer, on top of the default layer `0`        |
| `dwg_model_space_object()` | the model space `BLOCK_HEADER`, which owns the entities |
| `dwg_add_LINE()` etc.      | the entities, all UTF-8 in, copied by the library   |
| `dwg_add_handleref()`      | an absolute hard-pointer reference to the LAYER     |
| `ent->layer`, `ent->color.index` | layer and ACI colour of an entity (`ent` is the entity's `parent`) |
| `dwg_write_file()`         | encode as DWG                                       |
| `dwg_read_file()`          | read it back                                        |
| `dwg_ent_get_layer_name()` | the layer name of an entity, as the tools print it   |

All `dwg_add_*` calls return a pointer to the new object (or `NULL`), and the
document stays in memory only; `dwg_write_file()` is the single call that
serialises it.

## Making AutoCAD open the file without a repair dialog

A file written straight out of the `dwg_add_*` API is readable, but AutoCAD
reports *"已修复图形文件 / Drawing file was repaired"* on open. `AUDIT` names
three causes, all of which the "add" API leaves behind and all of which the
example fixes explicitly:

| AUDIT message | Cause | Fix in the example |
| ------------- | ----- | ------------------ |
| `AcDbLayerTableRecord: "EXAMPLE"  Color Out of Range  7` | `dwg_add_LAYER()` leaves the layer colour at ACI 0 | `layer->color.index = 7;` |
| `AcDbText(30)  width not in range  1.0` | `dwg_add_TEXT()` leaves `width_factor` at 0 | `text->width_factor = 1.0;` |
| `Removed 1 unread objects from entity lists.` | `dwg_insert_entity()` sets `nolinks` on some entities, so no `prev_entity`/`next_entity` handles are written | `ent->nolinks = 0;` |

With those three set, the file opens directly and
`powershell -File check-autocad.ps1` prints *"AutoCAD opened it without
repairing anything"*, i.e. AutoCAD's own `AUDIT` finds 0 errors.

The last one is the interesting one: whether the entity links are written
explicitly changes nothing in the DXF export and nothing in what
`dwg_read_file()` reads back — the entities, their layers and their colours
are identical in both cases — but it is what makes AutoCAD's recovery drop an
entry from the block's entity list.

## Rewriting an existing DWG

`dwgrewrite_example.exe <in.dwg> <out.dwg>` decodes the input into the
`Dwg_Data` structures and encodes those into a new file: a real read/write
round-trip, not a file copy. Defaults are `example_src.dwg` and
`example_dst.dwg`.

```powershell
cd build
./dwgrewrite_example.exe example_src.dwg example_dst.dwg
```

Only R_2 .. R_2000 can be written, so a newer input is converted, which is
what `programs/dwgrewrite.c` does with its "as r2000":

```
read  example_src.dwg: r2018, 24924 objects, 24406 entities
      r2018 is newer than R_2000, writing as R_2000
wrote example_dst.dwg: r2000
read  example_dst.dwg: r2000, 24926 objects, 24406 entities
```

### How faithful is a rewrite?

Measured by letting AutoCAD open the result
(`check-autocad.ps1`), with the 1.2 MB R2018 drawing used as input:

| input | object / entity count | AutoCAD |
| ----- | --------------------- | ------- |
| R2000 (saved out of AutoCAD) | 23527 / 23050 → 23527 / 23050, unchanged | opens cleanly, AUDIT: **0 errors** |
| R2018 (AC1032) | 24924 / 24406 → 24926 / 24406 | opens, but AutoCAD repairs 1575 2D polylines: *"在无顶点的二维多段线 (handle) 上增加两个顶点"* |

So LibreDWG's **R2000 encode path is faithful** — a R2000 file survives the
round-trip untouched. What is lossy is the **R2018 decoder**: for a drawing of
this kind it drops the vertices of many 2D POLYLINEs, and reading the same
file already reports `bit_read_RC buffer overflow` and `Object handle not
found` warnings.

If you need a file that AutoCAD opens without any repair, save the drawing as
**R2000** in AutoCAD first (SAVEAS → 2000), then rewrite that R2000 file:

```
read  src_r2000.dwg: r2000, 23527 objects, 23050 entities
wrote dst_from_r2000.dwg: r2000
read  dst_from_r2000.dwg: r2000, 23527 objects, 23050 entities
```

`check-autocad.ps1 -Dwg build/dst_from_r2000.dwg` then reports
*"OK: AutoCAD opened it without repairing anything (共发现 0 个错误...)"*.

## Notes and pitfalls

* **Only R_2 .. R_2000 can be written**, and R_2000 is what you want
  (`dwg_new_Document (R_2000, ...)`). Newer versions can be read, not written.
* **`dwg_write_file()` does not overwrite.** If the file exists it returns
  `DWG_ERR_IOERROR` (0x1000) and writes nothing; remove it first, as the
  example does with `remove (filename)`.
* **Write support must be compiled in.** It is the CMake default
  (`LIBREDWG_DISABLE_WRITE=OFF`); with Autotools make sure `--enable-write`
  is used. `dwg_new_Document`, `dwg_add_*`, `dwg_write_file` only exist then.
* **Same run-time library.** `dwg_new_Document()` allocates inside the
  library, so the library and the example must both use the DLL CRT
  (`/MD` Release, or `/MDd` Debug), otherwise the heaps differ and freeing
  the document crashes. That is why everything here is built Release.
* **Compiling the example as C++ on MSVC.** `dwg.h` does
  `#define restrict __restrict` for C++, which breaks the system headers
  included afterwards (`__declspec(restrict)` becomes `__declspec(__restrict)`
  → error C2485). The example is C, where the macro is not defined at all.
  If you must compile it as C++, include `<stdio.h>`, `<stdlib.h>` and
  `<string.h>` *before* `<dwg.h>` — as this file already does.
* **Windows needs `ENABLE_SHARED`**, so that `EXPORT` becomes
  `__declspec(dllimport)`; `CMakeLists.txt` sets it, and the DLL is copied
  next to the exe.
* Entities are added to model space. For paper space use
  `dwg_paper_space_object()`.

## 中文速览

用 LibreDWG 从零创建一个 DWG 文件的完整例子：

1. `dwg_new_Document (R_2000, 0, 0)` 新建空图纸（表、模型空间、图纸空间都已就绪）；
2. `dwg_add_LAYER (dwg, "EXAMPLE")` 新建图层；
3. `dwg_model_space_object (dwg)` 取得模型空间的 `BLOCK_HEADER`，用它添加
   LINE / CIRCLE / LWPOLYLINE / TEXT；
4. `dwg_add_handleref (dwg, DWG_HDL_HARDPTR, handle, NULL)` 建立到图层的硬指针引用，
   赋给实体的 `layer`（实体的 `parent` 就是公共的 `Dwg_Object_Entity`）；
5. `dwg_write_file ("example.dwg", dwg)` 写文件，再 `dwg_read_file()` 读回校验。

一键构建并运行：`powershell -ExecutionPolicy Bypass -File build.ps1`
验证 AutoCAD 能直接打开（不做修复）：`powershell -ExecutionPolicy Bypass -File check-autocad.ps1`

**让 AutoCAD 不再提示“已修复图形文件”**，必须补上 add API 没设置的三处：

| AUDIT 报的错 | 原因 | 例子里的写法 |
| --- | --- | --- |
| `Color Out of Range 7` | `dwg_add_LAYER()` 没设图层颜色（留下 ACI 0） | `layer->color.index = 7;` |
| `width not in range 1.0` | `dwg_add_TEXT()` 没设 `width_factor`（留下 0） | `text->width_factor = 1.0;` |
| `Removed 1 unread objects from entity lists.` | `dwg_insert_entity()` 给部分实体设了 `nolinks`，于是不写 `prev_entity`/`next_entity` 句柄 | `ent->nolinks = 0;` |

三条都补上后，AutoCAD 直接打开，`AUDIT` 报 0 个错误。

注意：只能写 R_2 ~ R_2000（推荐 R_2000）；库必须带写支持编译（CMake 默认开启）；
在 MSVC 上库与例子必须使用同一套运行时库（都用 Release）。

### 读一个 DWG 再原样写出新文件

`dwgrewrite_example.exe <输入.dwg> <输出.dwg>`：解码 → 重新编码，是真正的
读写往返，不是文件拷贝（默认 `example_src.dwg` → `example_dst.dwg`）。

```
cd build
.\dwgrewrite_example.exe example_src.dwg example_dst.dwg
```

关键结论（都用 AutoCAD 实测过）：

| 输入 | 结果 |
| --- | --- |
| **R2000** 文件 | 对象数/实体数完全不变，AutoCAD 直接打开，AUDIT **0 个错误** |
| **R2018** 文件 | 实体数不变，但 AutoCAD 打开时会修复 1575 条“无顶点的二维多段线” |

也就是说 **R2000 的编码路径是可靠的**，丢数据的环节是 **R2018 解码器**（读这个图时
它还会报 `bit_read_RC buffer overflow`、`Object handle not found`）。

想要 AutoCAD 完全不弹修复框：先用 AutoCAD 把图纸另存为 **R2000**，再重写这个 R2000
文件即可（实测 AUDIT 0 错误）。
