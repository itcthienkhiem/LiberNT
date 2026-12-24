/*
 * PROJECT:     LiberNT product name
 * LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
 * PURPOSE:     Name of the operating system shown to the user
 * COPYRIGHT:   Copyright 2026 LiberNT
 */

#pragma once

#define OS_BRAND_NAME "KienOS"

#define OS_BRAND_WIDEN_(Text) L##Text
#define OS_BRAND_WIDEN(Text)  OS_BRAND_WIDEN_(Text)
#define OS_BRAND_NAME_W       OS_BRAND_WIDEN(OS_BRAND_NAME)
