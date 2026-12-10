#ifndef KYNANGSO_DISPLAY_BULLETIN_H_
#define KYNANGSO_DISPLAY_BULLETIN_H_

#include <string>

namespace kynangso {

// Compact label/value pair shared by structured TFT bulletins.
struct DisplayBulletinRow {
    std::string label;
    std::string value;
};

}  // namespace kynangso

#endif  // KYNANGSO_DISPLAY_BULLETIN_H_
