#pragma once
#include <QString>
#include <QRegularExpression>
#include <optional>

class Money {
public:
    static constexpr qint64 limit = 99999900;
    static std::optional<qint64> parse(const QString &text) {
        static const QRegularExpression pattern(R"(^([0-9]{1,6})(?:\.([0-9]{1,2}))?$)");
        const auto m = pattern.match(text.trimmed());
        if (!m.hasMatch()) return {};
        const qint64 cents = m.captured(1).toLongLong()*100 +
            m.captured(2).leftJustified(2,'0').toInt();
        if (cents > limit) return {};
        return cents;
    }
    static QString format(qint64 cents) {
        const auto magnitude = cents < 0 ? quint64(-(cents+1))+1 : quint64(cents);
        return (cents<0 ? "-" : "") + QString::number(magnitude/100) + "."
            + QString::number(magnitude%100).rightJustified(2,'0');
    }
};
