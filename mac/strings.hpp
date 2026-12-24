#pragma once
#import <Foundation/Foundation.h>
#include <string>
inline NSString *ns(const std::wstring &value) {
    return [[NSString alloc] initWithBytes:value.data()
                                    length:value.size() * sizeof(wchar_t)
                                  encoding:NSUTF32LittleEndianStringEncoding]
               ?: @"";
}
inline std::wstring toWide(NSString *value) {
    if (!value.length)
        return {};
    NSData *bytes = [value dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
    if (!bytes.length)
        return {};
    std::wstring result(bytes.length / sizeof(wchar_t), 0);
    [bytes getBytes:result.data() length:bytes.length];
    return result;
}
