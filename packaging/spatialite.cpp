// Copyright (c) 2026 Mohsen Mazaheri. All rights reserved.
// SPDX-License-Identifier: LicenseRef-TerraGlide-Proprietary
//
// An empty spatialite.dll for the Windows package. gdal.dll from conda-forge does not start without a
// spatialite.dll, but the real one contains GPL code (librttopo), which cannot be shipped with this program.
// The program never opens SpatiaLite databases. GDAL works without it when no connection can be made.

struct sqlite3;

#define TG_EXPORT extern "C" __declspec(dllexport)

TG_EXPORT void* spatialite_alloc_connection()
{
    return nullptr; // "not available"; GDAL then skips the calls below
}

TG_EXPORT void spatialite_init_ex(sqlite3*, const void*, int) {}
TG_EXPORT void spatialite_cleanup_ex(const void*) {}
TG_EXPORT void spatialite_shutdown() {}

TG_EXPORT const char* spatialite_version()
{
    return "0.0.0";
}
