# SuplaDeviceGUI licensing

Copyright (c) 2026 krycha88.

SuplaDeviceGUI's project-authored code in this revision is free software:
you can redistribute it and/or modify it under the terms of the GNU General
Public License as published by the Free Software Foundation, either version 3
of the License, or (at your option) any later version.

SuplaDeviceGUI is distributed in the hope that it will be useful, but WITHOUT
ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS
FOR A PARTICULAR PURPOSE. See [LICENSE](LICENSE) for the complete terms.

The SPDX identifier for this grant is **GPL-3.0-or-later**.

## Scope and existing notices

This is the default license for project-authored source code, build scripts,
configuration and documentation supplied without a separate license notice.
It includes the author's contributions to this revision. It does not assert
ownership of third-party contributions or grant rights to assets whose
provenance has not been established.

Existing file-level licenses and copyright notices remain applicable to the
material they describe. In particular:

- `lib/` contains separately licensed components. Preserve their notices,
  licenses and author credits; they are not collectively relicensed here.
- Some files in `src/src/html/` retain AC SOFTWARE's
  `GPL-2.0-or-later` notices. Other source files retain their earlier
  GPL-2.0-or-later grants. These grants allow GPLv3 use and remain intact.
- Copied code and embedded assets retain their original terms even when
  located outside `lib/`. The font and icon arrays in `src/src/display/oled.h`
  and `src/src/display/display_common.cpp`
  are not assumed to become GPL-licensed through this default declaration.
- See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) for component versions,
  notice locations and unresolved provenance questions.

GPLv3 was selected because the bundled HLW8012 source declares GPLv3 or later
and Adafruit Unified Sensor uses Apache-2.0. SUPLA's inspected source notices
permit GPLv2 or later, allowing GPLv3 use. See the
[FSF compatibility explanation](https://www.gnu.org/licenses/gpl-faq.en.html#v2v3Compatibility)
and [Apache compatibility explanation](https://www.apache.org/licenses/GPL-compatibility.html).
This choice does not certify every possible firmware configuration: each
release must account for the actual components included in it.

## Earlier MIT releases

The previous project-level MIT notice is preserved verbatim in
[LICENSES/MIT-previous.txt](LICENSES/MIT-previous.txt) as a historical record.
Copies actually released under MIT retain that grant. The historical notice
does not offer newly GPL-licensed contributions under MIT or remove existing
third-party MIT notices. This change applies from the revision containing it;
no earlier release or repository history is rewritten.

## Source file annotations

For new project-authored C/C++ files, use a short header with the actual author
and applicable year, for example:

```cpp
// SPDX-FileCopyrightText: 2026 krycha88
// SPDX-License-Identifier: GPL-3.0-or-later
```

Keep existing authors and license notices when modifying a file. Do not paste
this header over third-party code or assets. Project-authored C/C++ sources
carry SPDX headers; files with earlier GPL-2.0-or-later grants retain that
identifier and their original notices. The mixed code/font/icon files
`src/src/display/oled.h` and `src/src/display/display_common.cpp` are excluded
from this header pass pending clarification of asset provenance. This repository does not claim complete REUSE annotation
coverage. New-file annotation rules are recorded in `AGENTS.md`.

## Distributing firmware

For every distributed binary or preprogrammed device:

1. Identify the exact source revision, environment and build flags. Include
   all local changes, relevant dependency revisions and the scripts and
   configuration needed to build and install that firmware.
2. Supply the applicable GPL text and complete corresponding source using a
   method permitted by GPLv3 section 6. A link only to a changing branch does
   not identify the source of a particular binary.
3. Preserve third-party notices and supply their required license texts with
   the distribution. The component table alone does not replace those texts.
4. Where GPLv3's User Product provisions apply, provide the required
   Installation Information as well as source.
5. Resolve the provenance questions in THIRD_PARTY_NOTICES.md for any affected
   component before publishing a firmware containing it. Check framework,
   SDK, toolchain and transitive component notices for the actual build.

GPL does not itself grant trademark rights or permission to use SUPLA's
official services or branding. Those are separate from this code license.
