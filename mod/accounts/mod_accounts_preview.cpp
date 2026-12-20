/*
This file is part of a custom tdesktop modification.
It is kept outside the official Telegram source tree.
*/
#include "mod/accounts/mod_accounts_preview.h"

#include "ui/qt_object_factory.h"
#include "ui/rp_widget.h"
#include "ui/widgets/buttons.h"
#include "ui/wrap/vertical_layout.h"

#include "styles/style_basic.h"
#include "styles/style_settings.h"
#include "styles/style_window.h"

#include "rpl/rpl.h"

#include <QtCore/QString>

#include <QtGui/QColor>
#include <QtGui/QPainter>

#include <algorithm>
#include <array>

namespace Mod::Accounts {
namespace {

[[nodiscard]] int PreviewAccountsCount() {
	const auto value = qgetenv("VIBEGRAM_PREVIEW_ACCOUNTS").trimmed();
	if (value.isEmpty()) {
		return 0;
	}
	auto ok = false;
	const auto count = value.toInt(&ok);
	return ok ? std::clamp(count, 0, 500) : 0;
}

class PreviewAvatar final : public Ui::RpWidget {
public:
	PreviewAvatar(QWidget *parent, int index)
	: Ui::RpWidget(parent)
	, _index(index) {
		setAttribute(Qt::WA_TransparentForMouseEvents);
	}

protected:
	void paintEvent(QPaintEvent *) override {
		static const auto colors = std::array<QRgb, 8>{
			0xE17076, 0x7BC862, 0x65AADD, 0xEE7A9B,
			0xA695E4, 0xFAA774, 0x7AC5C5, 0xD68FE2,
		};
		auto p = QPainter(this);
		p.setRenderHint(QPainter::Antialiasing);
		const auto skip = 2 * st::mainMenuAccountLine + st::lineWidth;
		const auto diameter = st::mainMenuAccountSize;
		const auto rect = QRectF(skip, skip, diameter, diameter);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(colors[_index % colors.size()]));
		p.drawEllipse(rect);
		p.setPen(Qt::white);
		auto font = p.font();
		font.setPixelSize(std::max(10, diameter / 2));
		font.setBold(true);
		p.setFont(font);
		p.drawText(
			rect,
			Qt::AlignCenter,
			QString(QChar(ushort(u'A' + (_index % 26)))));
	}

private:
	const int _index;
};

} // namespace

void AppendPreviewAccounts(Ui::VerticalLayout *container) {
	const auto count = PreviewAccountsCount();
	if (!container || count <= 0) {
		return;
	}
	for (auto i = 0; i != count; ++i) {
		auto button = object_ptr<Ui::SettingsButton>(
			container,
			rpl::single(u"Test Account "_q
				+ QString::number(i + 1).rightJustified(3, QChar('0'))),
			st::mainMenuAddAccountButton);
		const auto raw = button.data();
		const auto skip = 2 * st::mainMenuAccountLine + st::lineWidth;
		const auto full = st::mainMenuAccountSize + skip * 2;
		const auto left = st::mainMenuAddAccountButton.iconLeft
			+ (st::settingsIconAdd.width() - full) / 2;
		auto avatar = Ui::CreateChild<PreviewAvatar>(raw, i);
		raw->heightValue(
		) | rpl::on_next([=](int height) {
			avatar->setGeometry(left, (height - full) / 2, full, full);
		}, avatar->lifetime());
		container->add(std::move(button));
	}
}

} // namespace Mod::Accounts
