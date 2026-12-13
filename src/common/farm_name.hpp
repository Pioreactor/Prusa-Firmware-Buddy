#pragma once

namespace print_review {
// Local Connect uses COREONE_01, while DNS hostnames use coreone-01.
inline void normalize_printer_name(char *name) {
    for (; *name; ++name) {
        if (*name == '-') {
            *name = '_';
        } else if (*name >= 'a' && *name <= 'z') {
            *name -= 'a' - 'A';
        }
    }
}
} // namespace print_review
