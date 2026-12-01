#include "corrector.h"

#include <QRegularExpression>
#include <QSet>

namespace autoedit {
namespace {

const QString latinLetters = QStringLiteral("qwertyuiopasdfghjklzxcvbnm");
const QString russianLetters = QStringLiteral("йцукенгшщзфывапролдячсмить");

const QSet<QString> &englishWords() {
    static const QSet<QString> words{
        QStringLiteral("a"), QStringLiteral("about"), QStringLiteral("after"),
        QStringLiteral("again"), QStringLiteral("all"), QStringLiteral("also"),
        QStringLiteral("and"), QStringLiteral("are"), QStringLiteral("as"),
        QStringLiteral("at"), QStringLiteral("back"), QStringLiteral("be"),
        QStringLiteral("because"), QStringLiteral("been"), QStringLiteral("before"),
        QStringLiteral("between"), QStringLiteral("both"), QStringLiteral("but"),
        QStringLiteral("by"), QStringLiteral("can"), QStringLiteral("come"),
        QStringLiteral("could"), QStringLiteral("day"), QStringLiteral("did"),
        QStringLiteral("do"), QStringLiteral("does"), QStringLiteral("down"),
        QStringLiteral("each"), QStringLiteral("even"), QStringLiteral("every"),
        QStringLiteral("first"), QStringLiteral("for"), QStringLiteral("from"),
        QStringLiteral("get"), QStringLiteral("give"), QStringLiteral("go"),
        QStringLiteral("good"), QStringLiteral("great"), QStringLiteral("had"),
        QStringLiteral("has"), QStringLiteral("have"), QStringLiteral("he"),
        QStringLiteral("hello"), QStringLiteral("her"), QStringLiteral("here"),
        QStringLiteral("him"), QStringLiteral("his"), QStringLiteral("how"),
        QStringLiteral("i"), QStringLiteral("if"), QStringLiteral("in"),
        QStringLiteral("into"), QStringLiteral("is"), QStringLiteral("it"),
        QStringLiteral("just"), QStringLiteral("know"), QStringLiteral("last"),
        QStringLiteral("like"), QStringLiteral("long"), QStringLiteral("look"),
        QStringLiteral("make"), QStringLiteral("many"), QStringLiteral("me"),
        QStringLiteral("more"), QStringLiteral("most"), QStringLiteral("much"),
        QStringLiteral("must"), QStringLiteral("my"), QStringLiteral("new"),
        QStringLiteral("next"), QStringLiteral("no"), QStringLiteral("not"),
        QStringLiteral("now"), QStringLiteral("of"), QStringLiteral("off"),
        QStringLiteral("on"), QStringLiteral("one"), QStringLiteral("only"),
        QStringLiteral("or"), QStringLiteral("other"), QStringLiteral("our"),
        QStringLiteral("out"), QStringLiteral("over"), QStringLiteral("people"),
        QStringLiteral("please"), QStringLiteral("right"), QStringLiteral("said"),
        QStringLiteral("same"), QStringLiteral("see"), QStringLiteral("she"),
        QStringLiteral("should"), QStringLiteral("since"), QStringLiteral("small"),
        QStringLiteral("so"), QStringLiteral("some"), QStringLiteral("still"),
        QStringLiteral("such"), QStringLiteral("take"), QStringLiteral("than"),
        QStringLiteral("that"), QStringLiteral("the"), QStringLiteral("their"),
        QStringLiteral("them"), QStringLiteral("then"), QStringLiteral("there"),
        QStringLiteral("these"), QStringLiteral("they"), QStringLiteral("thing"),
        QStringLiteral("think"), QStringLiteral("this"), QStringLiteral("those"),
        QStringLiteral("time"), QStringLiteral("to"), QStringLiteral("too"),
        QStringLiteral("two"), QStringLiteral("under"), QStringLiteral("up"),
        QStringLiteral("use"), QStringLiteral("very"), QStringLiteral("want"),
        QStringLiteral("was"), QStringLiteral("we"), QStringLiteral("well"),
        QStringLiteral("were"), QStringLiteral("what"), QStringLiteral("when"),
        QStringLiteral("where"), QStringLiteral("which"), QStringLiteral("who"),
        QStringLiteral("will"), QStringLiteral("with"), QStringLiteral("work"),
        QStringLiteral("would"), QStringLiteral("yes"), QStringLiteral("you"),
        QStringLiteral("your"),
    };
    return words;
}

const QSet<QString> &russianWords() {
    static const QSet<QString> words{
        QStringLiteral("а"), QStringLiteral("без"), QStringLiteral("более"),
        QStringLiteral("большой"), QStringLiteral("бы"), QStringLiteral("быть"),
        QStringLiteral("в"), QStringLiteral("вас"), QStringLiteral("ваш"),
        QStringLiteral("весь"), QStringLiteral("вместе"), QStringLiteral("во"),
        QStringLiteral("вот"), QStringLiteral("время"), QStringLiteral("все"),
        QStringLiteral("всегда"), QStringLiteral("вы"), QStringLiteral("где"),
        QStringLiteral("да"), QStringLiteral("даже"), QStringLiteral("для"),
        QStringLiteral("до"), QStringLiteral("его"), QStringLiteral("если"),
        QStringLiteral("есть"), QStringLiteral("еще"), QStringLiteral("же"),
        QStringLiteral("за"), QStringLiteral("здесь"), QStringLiteral("и"),
        QStringLiteral("из"), QStringLiteral("или"), QStringLiteral("им"),
        QStringLiteral("их"), QStringLiteral("как"), QStringLiteral("какой"),
        QStringLiteral("когда"), QStringLiteral("кто"), QStringLiteral("ли"),
        QStringLiteral("лишь"), QStringLiteral("лучше"), QStringLiteral("мало"),
        QStringLiteral("между"), QStringLiteral("меня"), QStringLiteral("мне"),
        QStringLiteral("много"), QStringLiteral("может"), QStringLiteral("можно"),
        QStringLiteral("мой"), QStringLiteral("мы"), QStringLiteral("на"),
        QStringLiteral("надо"), QStringLiteral("наш"), QStringLiteral("не"),
        QStringLiteral("него"), QStringLiteral("нет"), QStringLiteral("ни"),
        QStringLiteral("них"), QStringLiteral("но"), QStringLiteral("ну"),
        QStringLiteral("о"), QStringLiteral("об"), QStringLiteral("один"),
        QStringLiteral("он"), QStringLiteral("она"), QStringLiteral("они"),
        QStringLiteral("оно"), QStringLiteral("от"), QStringLiteral("очень"),
        QStringLiteral("по"), QStringLiteral("под"), QStringLiteral("после"),
        QStringLiteral("потом"), QStringLiteral("почему"), QStringLiteral("при"),
        QStringLiteral("привет"), QStringLiteral("про"), QStringLiteral("раз"),
        QStringLiteral("с"), QStringLiteral("сам"), QStringLiteral("самый"),
        QStringLiteral("свой"), QStringLiteral("себя"), QStringLiteral("сейчас"),
        QStringLiteral("со"), QStringLiteral("так"), QStringLiteral("также"),
        QStringLiteral("такой"), QStringLiteral("там"), QStringLiteral("тебя"),
        QStringLiteral("тем"), QStringLiteral("то"), QStringLiteral("тогда"),
        QStringLiteral("тоже"), QStringLiteral("только"), QStringLiteral("тот"),
        QStringLiteral("тут"), QStringLiteral("ты"), QStringLiteral("у"),
        QStringLiteral("уже"), QStringLiteral("хорошо"), QStringLiteral("человек"),
        QStringLiteral("чем"), QStringLiteral("через"), QStringLiteral("что"),
        QStringLiteral("чтобы"), QStringLiteral("эта"), QStringLiteral("эти"),
        QStringLiteral("это"), QStringLiteral("этот"), QStringLiteral("я"),
    };
    return words;
}

QString mapLetters(const QString &word, bool toRussian) {
    QString result;
    result.reserve(word.size());
    const auto &source = toRussian ? latinLetters : russianLetters;
    const auto &target = toRussian ? russianLetters : latinLetters;
    for (const QChar character : word) {
        const QChar lowered = character.toLower();
        const qsizetype index = source.indexOf(lowered);
        if (index < 0) {
            result.append(character);
            continue;
        }
        QChar mapped = target.at(index);
        if (character.isUpper())
            mapped = mapped.toUpper();
        result.append(mapped);
    }
    return result;
}

QString correctWord(const QString &word) {
    bool hasLatin = false;
    bool hasCyrillic = false;
    for (const QChar character : word) {
        hasLatin |= character >= QLatin1Char('A') && character <= QLatin1Char('Z');
        hasLatin |= character >= QLatin1Char('a') && character <= QLatin1Char('z');
        hasCyrillic |= character.unicode() >= 0x0400 && character.unicode() <= 0x04FF;
    }
    if (hasLatin == hasCyrillic)
        return word;

    const QString normalized = word.toLower();
    if (hasLatin) {
        const QString candidate = mapLetters(word, true);
        if (!englishWords().contains(normalized) &&
            russianWords().contains(candidate.toLower()))
            return candidate;
    } else {
        const QString candidate = mapLetters(word, false);
        if (!russianWords().contains(normalized) &&
            englishWords().contains(candidate.toLower()))
            return candidate;
    }
    return word;
}

}

QString correctText(const QString &text) {
    static const QRegularExpression wordExpression(QStringLiteral("[\\p{L}]+"));
    QString corrected = text;
    auto match = wordExpression.globalMatch(text);
    while (match.hasNext()) {
        const auto wordMatch = match.next();
        const QString original = wordMatch.captured();
        const QString replacement = correctWord(original);
        if (replacement != original)
            corrected.replace(wordMatch.capturedStart(), original.size(), replacement);
    }
    return corrected;
}

}
