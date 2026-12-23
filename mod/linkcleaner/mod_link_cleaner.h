#pragma once

#include <QtCore/QString>
#include "rpl/rpl.h"

class QMimeData;
namespace Ui { class InputField; }

namespace Mod::LinkCleaner {

[[nodiscard]] bool Enabled();
void SetEnabled(bool enabled);
[[nodiscard]] bool PasteLinkEnabled();
[[nodiscard]] rpl::producer<bool> PasteLinkEnabledValue();
void SetPasteLinkEnabled(bool enabled);
[[nodiscard]] bool DisablePreview();
[[nodiscard]] rpl::producer<bool> DisablePreviewValue();
void SetDisablePreview(bool enabled);

[[nodiscard]] rpl::producer<> PreviewRemovalRequests(Ui::InputField *field);
[[nodiscard]] bool TryPaste(Ui::InputField *field, const QMimeData *data);

} // namespace Mod::LinkCleaner
