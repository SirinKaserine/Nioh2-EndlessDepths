#pragma once
namespace endless {
// Active UI/shortcuts keep their original 50 ms responsiveness. Hidden or
// background overlays poll at 4 Hz; their first appearance can take 250 ms.
inline unsigned overlay_poll_ms(bool foreground,bool active){return foreground&&active?50u:250u;}
}
