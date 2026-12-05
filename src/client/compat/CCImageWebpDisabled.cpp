// The pinned Cocos Win32 source calls this method for files classified as WebP.
// The Geometry Dash Lite asset inventory contains no WebP assets, so the Win64
// manifest omits the unlicensed/unpinned upstream WebP decoder and fails closed.
#include "platform/CCImage.h"

NS_CC_BEGIN

bool CCImage::_initWithWebpData(void*, int) {
    return false;
}

NS_CC_END
