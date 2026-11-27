#pragma once

#include <QChar>
#include <QDate>
#include <QLocale>
#include <QString>

// Um único QLocale para o programa todo (criar um QLocale a cada célula custa caro).
inline const QLocale &brazilLocale()
{
    static const QLocale locale(QLocale::Portuguese, QLocale::Brazil);
    return locale;
}

inline QString formatMoney(double value)
{
    return brazilLocale().toCurrencyString(value, QStringLiteral("R$"));
}

inline QString formatDate(const QDate &date)
{
    return date.isValid() ? date.toString(QStringLiteral("dd/MM/yyyy")) : QString();
}

// Remove acentos e ignora maiúsculas/minúsculas: "Camaçari" -> "camacari".
inline QString normalizedForSearch(const QString &text)
{
    const QString decomposed = text.normalized(QString::NormalizationForm_D);
    QString result;
    result.reserve(decomposed.size());
    for (const QChar character : decomposed) {
        if (character.category() != QChar::Mark_NonSpacing) {
            result.append(character.toCaseFolded());
        }
    }
    return result;
}
