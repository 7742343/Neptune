#pragma once
#include "text_geometry.hpp"
#include "../notifications/notifications.hpp"
namespace neptune::geometry {
// Caller retains these real owners; keep the binding alive while RenderApi is used.
struct NotificationBinding {Buffers* buffers;font::FontCache* cache;TextScratch* scratch;};
notifications::RenderApi notification_renderer(NotificationBinding&);
}
