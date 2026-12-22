#pragma once

#include <QtCore/QString>

class QMimeData;
namespace Ui { class InputField; }

namespace Mod::LinkCleaner {

[[nodiscard]] bool Enabled();
void SetEnabled(bool enabled);
[[nodiscard]] bool TryPaste(Ui::InputField *field, const QMimeData *data);

} // namespace Mod::LinkCleaner
