// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Perspicio OS
#include "ui/glyphprovider.h"

#include <QBuffer>
#include <QHash>
#include <QImageReader>

using namespace Qt::StringLiterals;

namespace {
struct Glyph { QByteArray stroke; QByteArray fill; QByteArray faint; };    // faint: traço a 30%

const QHash<QString, Glyph> &glyphs()
{
    static const QByteArray speaker = "M4 9.5h3.2L12 5.5v13L7.2 14.5H4z";
    static const QByteArray arcs[] = {"M8.6 15.4a4.8 4.8 0 0 1 6.8 0", "M5.7 12.4a9 9 0 0 1 12.6 0", "M2.8 9.3a13.2 13.2 0 0 1 18.4 0"};
    static const QByteArray dot = "M12 17.2a1.3 1.3 0 1 0 0 2.6a1.3 1.3 0 1 0 0-2.6z";
    static const QByteArray monitor = "M4 5h16v11H4z M9.5 20h5 M12 16v4";
    static const QHash<QString, Glyph> table = {
        {u"apps"_s, {{}, "M5 3.6h4a1.4 1.4 0 0 1 1.4 1.4v4A1.4 1.4 0 0 1 9 10.4H5A1.4 1.4 0 0 1 3.6 9V5A1.4 1.4 0 0 1 5 3.6z "
                         "M15 3.6h4a1.4 1.4 0 0 1 1.4 1.4v4a1.4 1.4 0 0 1-1.4 1.4h-4A1.4 1.4 0 0 1 13.6 9V5A1.4 1.4 0 0 1 15 3.6z "
                         "M5 13.6h4a1.4 1.4 0 0 1 1.4 1.4v4A1.4 1.4 0 0 1 9 20.4H5A1.4 1.4 0 0 1 3.6 19v-4A1.4 1.4 0 0 1 5 13.6z "
                         "M15 13.6h4a1.4 1.4 0 0 1 1.4 1.4v4a1.4 1.4 0 0 1-1.4 1.4h-4a1.4 1.4 0 0 1-1.4-1.4v-4a1.4 1.4 0 0 1 1.4-1.4z", {}}},
        {u"wifi-1"_s, {arcs[0], dot, arcs[1] + ' ' + arcs[2]}},
        {u"wifi-2"_s, {arcs[0] + ' ' + arcs[1], dot, arcs[2]}},
        {u"wifi-3"_s, {arcs[0] + ' ' + arcs[1] + ' ' + arcs[2], dot, {}}},
        {u"wifi-none"_s, {{}, {}, arcs[0] + ' ' + arcs[1] + ' ' + arcs[2] + " M12 18.5h.01"}},
        {u"wifi-off"_s, {"M4.5 4.5l15 15", {}, arcs[0] + ' ' + arcs[1] + ' ' + arcs[2] + " M12 18.5h.01"}},
        {u"wired"_s, {"M9 4h6v5H9z M4 15h6v5H4z M14 15h6v5h-6z M12 9v3 M7 15v-3h10v3", {}, {}}},
        {u"wired-off"_s, {{}, {}, "M9 4h6v5H9z M4 15h6v5H4z M14 15h6v5h-6z M12 9v3 M7 15v-3h10v3"}},
        {u"volume-0"_s, {speaker, {}, "M15.2 9.3a4 4 0 0 1 0 5.4 M17.8 6.8a7.6 7.6 0 0 1 0 10.4"}},
        {u"volume-1"_s, {speaker + " M15.2 9.3a4 4 0 0 1 0 5.4", {}, "M17.8 6.8a7.6 7.6 0 0 1 0 10.4"}},
        {u"volume-2"_s, {speaker + " M15.2 9.3a4 4 0 0 1 0 5.4 M17.8 6.8a7.6 7.6 0 0 1 0 10.4", {}, {}}},
        {u"volume-muted"_s, {speaker + " M15.5 9.5l5 5 M20.5 9.5l-5 5", {}, {}}},
        {u"brightness"_s, {"M12 8a4 4 0 1 0 0 8a4 4 0 1 0 0-8z M12 2.8v2 M12 19.2v2 M2.8 12h2 M19.2 12h2 M5.5 5.5l1.4 1.4 M17.1 17.1l1.4 1.4 M5.5 18.5l1.4-1.4 M17.1 6.9l1.4-1.4", {}, {}}},
        {u"bell"_s, {"M6.5 16.5V11a5.5 5.5 0 0 1 11 0v5.5l1.5 1.5H5z M10.3 20.5a2 2 0 0 0 3.4 0", {}, {}}},
        {u"bell-off"_s, {"M6.5 16.5V11a5.5 5.5 0 0 1 11 0v5.5l1.5 1.5H5z M10.3 20.5a2 2 0 0 0 3.4 0 M4.5 4.5l15 15", {}, {}}},
        {u"power"_s, {"M12 3.5v8 M7.3 6.6a7.5 7.5 0 1 0 9.4 0", {}, {}}},
        {u"restart"_s, {"M19.5 12a7.5 7.5 0 1 1-2.3-5.4 M19.5 3.8v4h-4", {}, {}}},
        {u"logout"_s, {"M13 4.5H6v15h7 M10.5 12h9.5 M16.5 8.5L20 12l-3.5 3.5", {}, {}}},
        {u"lock"_s, {"M6 11h12v9H6z M8.5 11V8a3.5 3.5 0 0 1 7 0v3", {}, {}}},
        {u"suspend"_s, {"M19.5 14.2A8 8 0 0 1 9.8 4.5a8 8 0 1 0 9.7 9.7z", {}, {}}},
        {u"check"_s, {"M5 12.5l4.5 4.5L19 7.5", {}, {}}},
        {u"close"_s, {"M6 6l12 12 M18 6L6 18", {}, {}}},
        {u"back"_s, {"M15 5l-7 7 7 7", {}, {}}},
        {u"forward"_s, {"M9 5l7 7-7 7", {}, {}}},
        {u"computer"_s, {monitor, {}, {}}},
    };
    return table;
}

QByteArray path(const QByteArray &d, const QByteArray &attributes)
{
    return d.isEmpty() ? QByteArray() : "<path d='" + d + "' " + attributes + "/>";
}
}

bool GlyphProvider::has(const QString &name) { return name.startsWith("battery-"_L1) || glyphs().contains(name); }

QImage GlyphProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    const QString name = id.section(u'/', 0, 0);
    const QByteArray color = '#' + id.section(u'/', 1, 1).toLatin1().left(6);
    const QByteArray stroke = "fill='none' stroke='" + color + "' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'";

    QByteArray svg = "<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24'>";
    if (name.startsWith("battery-"_L1)) {
        // battery-<porcentagem>[-charging]: o miolo acompanha a carga
        const int level = qBound(0, name.section(u'-', 1, 1).toInt(), 100);
        const bool charging = name.endsWith("-charging"_L1);
        svg += path("M4.6 7.5h12.8a1.6 1.6 0 0 1 1.6 1.6v5.8a1.6 1.6 0 0 1-1.6 1.6H4.6A1.6 1.6 0 0 1 3 14.9V9.1a1.6 1.6 0 0 1 1.6-1.6z M21.5 10.8v2.4", stroke);
        svg += "<rect x='5' y='9.5' height='5' rx='.6' width='" + QByteArray::number(12.0 * level / 100, 'f', 2)
            + "' fill='" + (level <= 15 && !charging ? QByteArray("#E5484D") : color) + "' "
            + (charging ? "opacity='.45'" : "") + "/>";
        if (charging)
            svg += path("M11.8 5.6L8.2 12.4h2.6l-.9 6 4.2-7.4h-2.8z", "fill='" + color + "'");
    } else {
        const Glyph glyph = glyphs().value(name);
        svg += path(glyph.faint, stroke + " opacity='.3'") + path(glyph.fill, "fill='" + color + "'") + path(glyph.stroke, stroke);
    }
    svg += "</svg>";

    QBuffer buffer(&svg);
    buffer.open(QIODevice::ReadOnly);
    QImageReader reader(&buffer, "svg");    // leitor de SVG do Qt, já exigido pela Perspicio UI
    const int side = requestedSize.width() > 0 ? requestedSize.width() : 24;
    reader.setScaledSize({side, side});
    const QImage image = reader.read();
    if (size)
        *size = image.size();
    return image;
}
