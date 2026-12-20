#pragma once
#ifndef AUTOCONF_EXPORT_H
#define AUTOCONF_EXPORT_H

#if defined(_WIN32)
    #if defined(_RCM_SHARED_)
        #if defined(REGEX_EXPORTS)
            #define REGEX_API __declspec(dllexport)
        #else
            #define REGEX_API __declspec(dllimport)
        #endif
    #else
        #define REGEX_API
    #endif
#elif defined(__GNUC__) || defined(__clang__)
    #define REGEX_API __attribute__((visibility("default")))
#else
    #define REGEX_API
#endif

#endif
