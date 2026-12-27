#pragma once

// KOMBATRULES_API shares functions between modules. Unreal defines it on the command line, as DLLEXPORT or DLLIMPORT, but says
// what those two are only in its own headers, which are not used in here. Elsewhere it means nothing.
#ifndef KOMBATRULES_API
#define KOMBATRULES_API
#elif defined(_MSC_VER) && !defined(DLLEXPORT)
#define DLLEXPORT __declspec(dllexport)
#define DLLIMPORT __declspec(dllimport)
#endif
