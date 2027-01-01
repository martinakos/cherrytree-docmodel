/*
 * ct_delta_engine.cc
 *
 * Copyright 2026 Martin Tosas <https://github.com/martinakos>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston,
 * MA 02110-1301, USA.
 */

#include "ct_delta_engine.h"
#include "ct_const.h"
#include "ct_logging.h"
#include <glibmm.h>
#include <optional>
#include <map>
#include <algorithm>
#include <sstream>
#include <vector>

namespace {

std::vector<std::string> splitPipe(const std::string& s)
{
    std::vector<std::string> parts;
    size_t start = 0;
    while (start <= s.size()) {
        size_t pos = s.find('|', start);
        if (pos == std::string::npos) {
            parts.push_back(s.substr(start));
            break;
        }
        parts.push_back(s.substr(start, pos - start));
        start = pos + 1;
    }
    return parts;
}

std::map<std::string, std::string> parseAttrs(const std::string& s)
{
    std::map<std::string, std::string> attrs;
    if (s.empty()) return attrs;
    size_t start = 0;
    while (start < s.size()) {
        size_t semi = s.find(';', start);
        std::string token = (semi == std::string::npos) ? s.substr(start) : s.substr(start, semi - start);
        size_t eq = token.find('=');
        if (eq != std::string::npos) {
            attrs[token.substr(0, eq)] = token.substr(eq + 1);
        }
        if (semi == std::string::npos) break;
        start = semi + 1;
    }
    return attrs;
}

CtFormatChange parseFormatChange(const std::vector<std::string>& parts, size_t startIdx)
{
    CtFormatChange change;
    for (size_t i = startIdx; i < parts.size(); ++i) {
        const auto& sc = parts[i];
        size_t c1 = sc.find(',');
        if (c1 == std::string::npos) continue;
        size_t c2 = sc.find(',', c1 + 1);
        if (c2 == std::string::npos) continue;

        int offset = std::stoi(sc.substr(0, c1));
        int length = std::stoi(sc.substr(c1 + 1, c2 - c1 - 1));
        std::string oldVal = sc.substr(c2 + 1);
        bool had = !oldVal.empty();
        change.changes.emplace_back(offset, length, oldVal, had);
    }
    return change;
}

bool reverseINS(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    int offset = std::stoi(parts[1]);
    Glib::ustring text = Glib::Base64::decode(parts[2]);
    content.deleteRange(offset, text.size());
    return true;
}

bool forwardINS(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    int offset = std::stoi(parts[1]);
    Glib::ustring text = Glib::Base64::decode(parts[2]);
    auto attrs = (parts.size() > 3) ? parseAttrs(parts[3]) : std::map<std::string, std::string>{};
    content.insertText(offset, text, attrs);
    return true;
}

bool reverseDEL(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 2) return false;
    int start = std::stoi(parts[1]);
    CtDeletedContent deleted(start);

    for (size_t i = 2; i < parts.size(); ++i) {
        if (parts[i].empty()) continue;
        char prefix = parts[i][0];
        std::string payload = parts[i].substr(1);

        if (prefix == 'T') {
            Glib::ustring text = Glib::Base64::decode(payload);
            auto attrs = (i + 1 < parts.size()) ? parseAttrs(parts[i + 1]) : std::map<std::string, std::string>{};
            deleted.elements.emplace_back(CtTextSpan(text, attrs));
            ++i;
        } else if (prefix == 'W') {
            std::string widgetXml = Glib::Base64::decode(payload);
            CtWidgetDesc wd = CtWidgetDesc::fromXml(widgetXml);
            deleted.elements.emplace_back(wd);
        }
    }

    content.reinsertContent(deleted);
    return true;
}

bool forwardDEL(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 2) return false;
    int start = std::stoi(parts[1]);

    int totalLen = 0;
    for (size_t i = 2; i < parts.size(); ++i) {
        if (parts[i].empty()) continue;
        char prefix = parts[i][0];
        std::string payload = parts[i].substr(1);

        if (prefix == 'T') {
            Glib::ustring text = Glib::Base64::decode(payload);
            totalLen += text.size();
            ++i;
        } else if (prefix == 'W') {
            totalLen += 1;
        }
    }

    content.deleteRange(start, totalLen);
    return true;
}

bool reverseFMT(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    int start = std::stoi(parts[1]);
    int length = std::stoi(parts[2]);
    const std::string& attr = parts[3];
    auto change = parseFormatChange(parts, 5);
    content.restoreFormat(start, length, attr, change);
    return true;
}

bool forwardFMT(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    int start = std::stoi(parts[1]);
    int length = std::stoi(parts[2]);
    const std::string& attr = parts[3];
    const std::string& value = parts[4];
    content.applyFormat(start, length, attr, value);
    return true;
}

bool reverseRFM(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    int start = std::stoi(parts[1]);
    int length = std::stoi(parts[2]);
    const std::string& attr = parts[3];
    auto change = parseFormatChange(parts, 5);
    content.restoreFormat(start, length, attr, change);
    return true;
}

bool forwardRFM(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    int start = std::stoi(parts[1]);
    int length = std::stoi(parts[2]);
    const std::string& attr = parts[3];
    content.removeFormat(start, length, attr);
    return true;
}

bool reverseTED(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    std::string oldXml = Glib::Base64::decode(parts[1]);
    content = CtNodeContent::fromXml(oldXml, nullptr);
    return true;
}

bool forwardTED(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    std::string newXml = Glib::Base64::decode(parts[2]);
    content = CtNodeContent::fromXml(newXml, nullptr);
    return true;
}

bool reverseWIns(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    int offset = std::stoi(parts[1]);
    content.removeWidget(offset);
    return true;
}

bool forwardWIns(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    int offset = std::stoi(parts[1]);
    std::string widgetXml = Glib::Base64::decode(parts[2]);
    CtWidgetDesc wd = CtWidgetDesc::fromXml(widgetXml);
    content.insertWidget(offset, wd);
    return true;
}

bool reverseWMod(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 4) return false;
    int offset = std::stoi(parts[1]);
    std::string oldXml = Glib::Base64::decode(parts[2]);
    CtWidgetDesc oldDesc = CtWidgetDesc::fromXml(oldXml);
    // unparsable XML (e.g. unescaped attributes in older entries) would replace the widget with nothing
    if (oldDesc.type == CtAnchWidgType::None) return false;
    content.replaceWidget(offset, oldDesc);
    return true;
}

bool forwardWMod(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 4) return false;
    int offset = std::stoi(parts[1]);
    std::string newXml = Glib::Base64::decode(parts[3]);
    CtWidgetDesc newDesc = CtWidgetDesc::fromXml(newXml);
    if (newDesc.type == CtAnchWidgType::None) return false;
    content.replaceWidget(offset, newDesc);
    return true;
}

bool reverseTCel(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 6) return false;
    int offset = std::stoi(parts[1]);
    size_t row = std::stoul(parts[2]);
    size_t col = std::stoul(parts[3]);
    Glib::ustring oldText = Glib::Base64::decode(parts[4]);
    content.setWidgetTableCell(offset, row, col, oldText);
    return true;
}

bool forwardTCel(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 6) return false;
    int offset = std::stoi(parts[1]);
    size_t row = std::stoul(parts[2]);
    size_t col = std::stoul(parts[3]);
    Glib::ustring newText = Glib::Base64::decode(parts[5]);
    content.setWidgetTableCell(offset, row, col, newText);
    return true;
}

bool reverseCBed(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 4) return false;
    int offset = std::stoi(parts[1]);
    std::string oldContent = Glib::Base64::decode(parts[2]);
    content.setWidgetContentData(offset, oldContent);
    return true;
}

bool forwardCBed(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 4) return false;
    int offset = std::stoi(parts[1]);
    std::string newContent = Glib::Base64::decode(parts[3]);
    content.setWidgetContentData(offset, newContent);
    return true;
}

bool reverseRCel(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 6) return false;
    int offset = std::stoi(parts[1]);
    size_t row = std::stoul(parts[2]);
    size_t col = std::stoul(parts[3]);
    std::string oldXml = Glib::Base64::decode(parts[4]);
    CtCellContent oldCell = CtCellContent::fromXml(oldXml);
    content.setWidgetRichTableCell(offset, row, col, oldCell);
    return true;
}

bool forwardRCel(CtNodeContent& content, const std::vector<std::string>& parts)
{
    if (parts.size() < 6) return false;
    int offset = std::stoi(parts[1]);
    size_t row = std::stoul(parts[2]);
    size_t col = std::stoul(parts[3]);
    std::string newXml = Glib::Base64::decode(parts[5]);
    CtCellContent newCell = CtCellContent::fromXml(newXml);
    content.setWidgetRichTableCell(offset, row, col, newCell);
    return true;
}

// ─── Changes around pictures ─────────────────────────────────────────────────
//
// RPL|START|NUM|ELEMENT|ELEMENT... has the part of a page that is different: the NUM elements of before, and then
// the ones of after. CRpl|OFFSET|ROW|COL|START|NUM|... is the same in a cell of a table. The data of an object that is
// in both is left out, and there is its hash: the replay takes it from the page. Morello writes the same

// In the XML of an object, in the place of its data
constexpr const char* SAME_DATA{"same_data"};
// Smaller data is always written
constexpr size_t MIN_SAME_DATA{200};

using DataByHash = std::map<std::string, CtContentData>;

template<class DESC, class FUNC> void for_each_object(DESC& desc, const FUNC& f)
{
    f(desc);
    for (auto& row : desc.richTableData) {
        for (auto& cell : row) {
            for (auto& embedded : cell.embeddedWidgets) for_each_object(embedded, f);
        }
    }
}

std::string hash_of(const CtContentData& data)
{
    gchar* const pHash = g_compute_checksum_for_data(G_CHECKSUM_SHA1, reinterpret_cast<const guchar*>(data.str().data()), data.size());
    const std::string hash{pHash};
    g_free(pHash);
    return hash;
}

DataByHash data_of(const std::vector<CtContentElement>& elements)
{
    DataByHash ret;
    for (const CtContentElement& element : elements) {
        if (!element.isWidget()) continue;
        for_each_object(element.widget, [&ret](const CtWidgetDesc& desc) {
            if (desc.contentData.size() >= MIN_SAME_DATA) ret.emplace(hash_of(desc.contentData), desc.contentData);
        });
    }
    return ret;
}

// T<text>:<name>:<value>:<name>:<value>... or W<XML of the object>, all in base64
std::string write_element(const CtContentElement& element, const DataByHash& there)
{
    if (element.isTextSpan()) {
        std::string ret = "T" + Glib::Base64::encode(element.textSpan.text);
        for (const auto& attribute : element.textSpan.attributes) ret += ":" + Glib::Base64::encode(attribute.first) + ":" + Glib::Base64::encode(attribute.second);
        return ret;
    }
    CtWidgetDesc widget = element.widget;
    for_each_object(widget, [&there](CtWidgetDesc& desc) {
        if (desc.contentData.size() < MIN_SAME_DATA) return;
        const std::string hash = hash_of(desc.contentData);
        if (0u == there.count(hash)) return;
        desc.contentData.clear();
        desc.setProperty(SAME_DATA, hash);
    });
    return "W" + Glib::Base64::encode(widget.toXml().raw());
}

CtContentElement read_element(const std::string& part)
{
    if (part.empty()) throw std::runtime_error{"no element"};
    if ('W' == part.front()) {
        const CtWidgetDesc widget = CtWidgetDesc::fromXml(Glib::Base64::decode(part.substr(1)));
        if (CtAnchWidgType::None == widget.type) throw std::runtime_error{"no object"};
        return CtContentElement{widget};
    }
    if ('T' != part.front()) throw std::runtime_error{"unknown element"};
    std::vector<std::string> fields;
    for (size_t start = 1; start <= part.size();) {
        const size_t end = std::min(part.find(':', start), part.size());
        fields.push_back(Glib::Base64::decode(part.substr(start, end - start)));
        start = end + 1;
    }
    if (fields.empty()) throw std::runtime_error{"no text"};
    CtTextSpan span{fields.front()};
    for (size_t i = 1; i + 1 < fields.size(); i += 2) span.attributes[fields[i]] = fields[i + 1];
    return CtContentElement{span};
}

CtNodeContent content_of(const std::vector<CtContentElement>& elements)
{
    CtNodeContent ret;
    CtDeletedContent added{0};
    added.elements = elements;
    ret.reinsertContent(added);
    return ret;
}

// A cell as a page, and back
CtNodeContent from_cell(const CtCellContent& cell)
{
    std::vector<CtWidgetDesc> objects = cell.embeddedWidgets;
    std::stable_sort(objects.begin(), objects.end(), [](const CtWidgetDesc& a, const CtWidgetDesc& b) { return a.getCharOffset() < b.getCharOffset(); });
    std::vector<CtContentElement> elements;
    int position{0};
    auto itObject = objects.begin();
    const auto f_objects_here = [&]() {
        for (; itObject != objects.end() && itObject->getCharOffset() <= position; ++itObject, ++position) elements.emplace_back(*itObject);
    };
    f_objects_here();
    for (const CtTextSpan& span : cell.textSpans) {
        Glib::ustring text = span.text;
        while (!text.empty()) {
            const int left = static_cast<int>(text.length());
            const int length = itObject == objects.end() ? left : std::min(left, itObject->getCharOffset() - position);
            elements.emplace_back(CtTextSpan{text.substr(0, static_cast<size_t>(length)), span.attributes});
            text = text.substr(static_cast<size_t>(length));
            position += length;
            f_objects_here();
        }
    }
    for (; itObject != objects.end(); ++itObject) elements.emplace_back(*itObject);
    return content_of(elements);
}

CtCellContent to_cell(const CtNodeContent& content)
{
    CtCellContent ret;
    int position{0};
    for (const CtContentElement& element : content.getElements()) {
        if (element.isWidget()) {
            ret.embeddedWidgets.push_back(element.widget);
            ret.embeddedWidgets.back().setProperty("char_offset", std::to_string(position));
        }
        else if (!ret.textSpans.empty() && ret.textSpans.back().attributes == element.textSpan.attributes) ret.textSpans.back().text += element.textSpan.text;
        else ret.textSpans.push_back(element.textSpan);
        position += static_cast<int>(element.length());
    }
    return ret;
}

std::string write_change(const int start, const std::vector<CtContentElement>& before, const std::vector<CtContentElement>& after)
{
    const DataByHash inBefore = data_of(before), inAfter = data_of(after);
    std::string ret = std::to_string(start) + "|" + std::to_string(before.size());
    for (const CtContentElement& element : before) ret += "|" + write_element(element, inAfter);
    for (const CtContentElement& element : after) ret += "|" + write_element(element, inBefore);
    return ret;
}

std::string write_change(const CtNodeContent& before, const CtNodeContent& after)
{
    const CtContentChange change = CtDeltaEngine::changedRange(before, after);
    if (change.start < 0) return write_change(0, {}, {});
    return write_change(change.start, before.extractRange(change.start, change.endBefore - change.start).elements,
                        after.extractRange(change.start, change.endAfter - change.start).elements);
}

bool has_same_data(const std::vector<CtContentElement>& before, const std::vector<CtContentElement>& after)
{
    const DataByHash inBefore = data_of(before);
    if (inBefore.empty()) return false;
    const DataByHash inAfter = data_of(after);
    return std::any_of(inBefore.begin(), inBefore.end(), [&inAfter](const auto& data) { return inAfter.count(data.first) > 0u; });
}

// parts has the change from the position first on. False, and the content is as it was, when it does not fit
bool replay_change(CtNodeContent& content, const std::vector<std::string>& parts, const size_t first, const bool isForward)
{
    const int start = std::stoi(parts.at(first));
    const size_t numBefore = std::stoul(parts.at(first + 1u));
    std::vector<CtContentElement> before, after;
    for (size_t i = first + 2u; i < parts.size(); ++i) (i < first + 2u + numBefore ? before : after).push_back(read_element(parts[i]));
    if (before.size() != numBefore || start < 0) return false;
    const CtNodeContent removed = content_of(isForward ? before : after);
    std::vector<CtContentElement>& added = isForward ? after : before;
    const int length = static_cast<int>(removed.length());
    if (start + length > static_cast<int>(content.length()) || removed.getText() != content.getText(start, start + length)) return false;
    bool isComplete{true};
    std::optional<DataByHash> there;
    for (CtContentElement& element : added) {
        if (!element.isWidget()) continue;
        for_each_object(element.widget, [&](CtWidgetDesc& desc) {
            const std::string hash = desc.getProperty(SAME_DATA);
            if (hash.empty()) return;
            if (!there) there = data_of(content.extractRange(start, length).elements);
            const auto it = there->find(hash);
            if (it == there->end()) { isComplete = false; return; }
            desc.contentData = it->second;
            desc.properties.erase(SAME_DATA);
        });
    }
    if (!isComplete) return false;
    (void)content.deleteRange(start, length);
    CtDeletedContent toInsert{start};
    toInsert.elements = std::move(added);
    content.reinsertContent(toInsert);
    return true;
}

bool applyRPL(CtNodeContent& content, const std::vector<std::string>& parts, const bool isForward)
{
    return parts.size() >= 3 && replay_change(content, parts, 1, isForward);
}

bool applyCRpl(CtNodeContent& content, const std::vector<std::string>& parts, const bool isForward)
{
    if (parts.size() < 6) return false;
    const int offset = std::stoi(parts[1]);
    const size_t row = std::stoul(parts[2]), col = std::stoul(parts[3]);
    const CtWidgetDesc table = content.getWidgetDescAt(offset);
    if (row >= table.richTableData.size() || col >= table.richTableData[row].size()) return false;
    CtNodeContent cell = from_cell(table.richTableData[row][col]);
    return replay_change(cell, parts, 4, isForward) && content.setWidgetRichTableCell(offset, row, col, to_cell(cell));
}

bool applySingleReverse(CtNodeContent& content, const std::string& line)
{
    auto parts = splitPipe(line);
    if (parts.empty()) return false;

    const std::string& type = parts[0];
    if (type == "INS") return reverseINS(content, parts);
    if (type == "DEL") return reverseDEL(content, parts);
    if (type == "FMT") return reverseFMT(content, parts);
    if (type == "RFM") return reverseRFM(content, parts);
    if (type == "TED") return reverseTED(content, parts);
    if (type == "WIns") return reverseWIns(content, parts);
    if (type == "WMod") return reverseWMod(content, parts);
    if (type == "TCel") return reverseTCel(content, parts);
    if (type == "CBed") return reverseCBed(content, parts);
    if (type == "RCel") return reverseRCel(content, parts);
    if (type == "RPL") return applyRPL(content, parts, false/*isForward*/);
    if (type == "CRpl") return applyCRpl(content, parts, false/*isForward*/);
    return false;
}

bool applySingleForward(CtNodeContent& content, const std::string& line)
{
    auto parts = splitPipe(line);
    if (parts.empty()) return false;

    const std::string& type = parts[0];
    if (type == "INS") return forwardINS(content, parts);
    if (type == "DEL") return forwardDEL(content, parts);
    if (type == "FMT") return forwardFMT(content, parts);
    if (type == "RFM") return forwardRFM(content, parts);
    if (type == "TED") return forwardTED(content, parts);
    if (type == "WIns") return forwardWIns(content, parts);
    if (type == "WMod") return forwardWMod(content, parts);
    if (type == "TCel") return forwardTCel(content, parts);
    if (type == "CBed") return forwardCBed(content, parts);
    if (type == "RCel") return forwardRCel(content, parts);
    if (type == "RPL") return applyRPL(content, parts, true/*isForward*/);
    if (type == "CRpl") return applyCRpl(content, parts, true/*isForward*/);
    return false;
}

const std::string kUndoneMark{"UNDO\n"};

// The delta without the undo mark, and whether it had one
bool stripUndoneMark(const std::string& deltaData, std::string& rest)
{
    if (deltaData.compare(0, kUndoneMark.size(), kUndoneMark) != 0) return false;
    rest = deltaData.substr(kUndoneMark.size());
    return true;
}

std::vector<std::string> splitLines(const std::string& s)
{
    std::vector<std::string> lines;
    std::istringstream stream(s);
    std::string line;
    while (std::getline(stream, line)) {
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

bool reverseDSt(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size() || canvases[ci].strokes.empty()) return false;
    canvases[ci].strokes.pop_back();
    return true;
}

bool forwardDSt(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    std::string strokeData = Glib::Base64::decode(parts[2]);
    canvases[ci].strokes.push_back(CtDeltaEngine::deserializeStroke(strokeData));
    return true;
}

bool reverseESt(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 4) return false;
    size_t ci = std::stoul(parts[1]);
    size_t si = std::stoul(parts[2]);
    if (ci >= canvases.size()) return false;
    std::string strokeData = Glib::Base64::decode(parts[3]);
    auto stroke = CtDeltaEngine::deserializeStroke(strokeData);
    auto& strokes = canvases[ci].strokes;
    if (si <= strokes.size()) {
        strokes.insert(strokes.begin() + si, std::move(stroke));
    } else {
        strokes.push_back(std::move(stroke));
    }
    return true;
}

bool forwardESt(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 4) return false;
    size_t ci = std::stoul(parts[1]);
    size_t si = std::stoul(parts[2]);
    if (ci >= canvases.size() || si >= canvases[ci].strokes.size()) return false;
    canvases[ci].strokes.erase(canvases[ci].strokes.begin() + si);
    return true;
}

bool reverseRSt(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    size_t ci = std::stoul(parts[1]);
    size_t si = std::stoul(parts[2]);
    double oldRot = ct_double_from_str(parts[3]);
    if (ci >= canvases.size() || si >= canvases[ci].strokes.size()) return false;
    canvases[ci].strokes[si].rotation = oldRot;
    return true;
}

bool forwardRSt(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    size_t ci = std::stoul(parts[1]);
    size_t si = std::stoul(parts[2]);
    double newRot = ct_double_from_str(parts[4]);
    if (ci >= canvases.size() || si >= canvases[ci].strokes.size()) return false;
    canvases[ci].strokes[si].rotation = newRot;
    return true;
}

bool reverseMSt(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    size_t ci = std::stoul(parts[1]);
    size_t si = std::stoul(parts[2]);
    if (ci >= canvases.size() || si >= canvases[ci].strokes.size()) return false;
    std::string oldPtsData = Glib::Base64::decode(parts[3]);
    canvases[ci].strokes[si].points = CtDeltaEngine::deserializePoints(oldPtsData);
    return true;
}

bool forwardMSt(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    size_t ci = std::stoul(parts[1]);
    size_t si = std::stoul(parts[2]);
    if (ci >= canvases.size() || si >= canvases[ci].strokes.size()) return false;
    std::string newPtsData = Glib::Base64::decode(parts[4]);
    canvases[ci].strokes[si].points = CtDeltaEngine::deserializePoints(newPtsData);
    return true;
}

bool reverseSPr(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    size_t ci = std::stoul(parts[1]);
    size_t si = std::stoul(parts[2]);
    if (ci >= canvases.size() || si >= canvases[ci].strokes.size()) return false;
    canvases[ci].strokes[si] = CtDeltaEngine::deserializeStroke(Glib::Base64::decode(parts[3]));
    return true;
}

bool forwardSPr(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 5) return false;
    size_t ci = std::stoul(parts[1]);
    size_t si = std::stoul(parts[2]);
    if (ci >= canvases.size() || si >= canvases[ci].strokes.size()) return false;
    canvases[ci].strokes[si] = CtDeltaEngine::deserializeStroke(Glib::Base64::decode(parts[4]));
    return true;
}

bool reverseACv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    canvases.erase(canvases.begin() + ci);
    return true;
}

bool forwardACv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    size_t ci = std::stoul(parts[1]);
    std::string canvasData = Glib::Base64::decode(parts[2]);
    auto canvas = CtDeltaEngine::deserializeCanvas(canvasData);
    if (ci <= canvases.size()) {
        canvases.insert(canvases.begin() + ci, std::move(canvas));
    } else {
        canvases.push_back(std::move(canvas));
    }
    return true;
}

bool reverseDCv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    size_t ci = std::stoul(parts[1]);
    std::string canvasData = Glib::Base64::decode(parts[2]);
    auto canvas = CtDeltaEngine::deserializeCanvas(canvasData);
    if (ci <= canvases.size()) {
        canvases.insert(canvases.begin() + ci, std::move(canvas));
    } else {
        canvases.push_back(std::move(canvas));
    }
    return true;
}

bool forwardDCv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 3) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    canvases.erase(canvases.begin() + ci);
    return true;
}

bool reverseMCv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 6) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    canvases[ci].x = ct_double_from_str(parts[2]);
    canvases[ci].y = ct_double_from_str(parts[3]);
    return true;
}

bool forwardMCv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 6) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    canvases[ci].x = ct_double_from_str(parts[4]);
    canvases[ci].y = ct_double_from_str(parts[5]);
    return true;
}

bool reverseRCv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 10) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    canvases[ci].x = ct_double_from_str(parts[2]);
    canvases[ci].y = ct_double_from_str(parts[3]);
    canvases[ci].width = ct_double_from_str(parts[4]);
    canvases[ci].height = ct_double_from_str(parts[5]);
    return true;
}

bool forwardRCv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 10) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    canvases[ci].x = ct_double_from_str(parts[6]);
    canvases[ci].y = ct_double_from_str(parts[7]);
    canvases[ci].width = ct_double_from_str(parts[8]);
    canvases[ci].height = ct_double_from_str(parts[9]);
    return true;
}

bool reversePCv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 12) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    canvases[ci].name = Glib::Base64::decode(parts[2]);
    canvases[ci].bgColor = parts[4];
    canvases[ci].bgOpacity = ct_double_from_str(parts[6]);
    canvases[ci].cornerRadius = ct_double_from_str(parts[8]);
    canvases[ci].showBorderWhenInactive = (parts[10] == "1");
    return true;
}

bool forwardPCv(std::vector<CtDrawingCanvas>& canvases, const std::vector<std::string>& parts)
{
    if (parts.size() < 12) return false;
    size_t ci = std::stoul(parts[1]);
    if (ci >= canvases.size()) return false;
    canvases[ci].name = Glib::Base64::decode(parts[3]);
    canvases[ci].bgColor = parts[5];
    canvases[ci].bgOpacity = ct_double_from_str(parts[7]);
    canvases[ci].cornerRadius = ct_double_from_str(parts[9]);
    canvases[ci].showBorderWhenInactive = (parts[11] == "1");
    return true;
}

bool applySingleReverseDrawing(std::vector<CtDrawingCanvas>& canvases, const std::string& line)
{
    auto parts = splitPipe(line);
    if (parts.empty()) return false;
    const std::string& type = parts[0];
    if (type == "DSt") return reverseDSt(canvases, parts);
    if (type == "ESt") return reverseESt(canvases, parts);
    if (type == "RSt") return reverseRSt(canvases, parts);
    if (type == "MSt") return reverseMSt(canvases, parts);
    if (type == "SPr") return reverseSPr(canvases, parts);
    if (type == "ACv") return reverseACv(canvases, parts);
    if (type == "DCv") return reverseDCv(canvases, parts);
    if (type == "MCv") return reverseMCv(canvases, parts);
    if (type == "RCv") return reverseRCv(canvases, parts);
    if (type == "PCv") return reversePCv(canvases, parts);
    return false;
}

bool applySingleForwardDrawing(std::vector<CtDrawingCanvas>& canvases, const std::string& line)
{
    auto parts = splitPipe(line);
    if (parts.empty()) return false;
    const std::string& type = parts[0];
    if (type == "DSt") return forwardDSt(canvases, parts);
    if (type == "ESt") return forwardESt(canvases, parts);
    if (type == "RSt") return forwardRSt(canvases, parts);
    if (type == "MSt") return forwardMSt(canvases, parts);
    if (type == "SPr") return forwardSPr(canvases, parts);
    if (type == "ACv") return forwardACv(canvases, parts);
    if (type == "DCv") return forwardDCv(canvases, parts);
    if (type == "MCv") return forwardMCv(canvases, parts);
    if (type == "RCv") return forwardRCv(canvases, parts);
    if (type == "PCv") return forwardPCv(canvases, parts);
    return false;
}

} // anonymous namespace

/*static*/std::string CtDeltaEngine::pageChangeAroundData(const CtNodeContent& before, const CtNodeContent& after)
{
    return has_same_data(before.getElements(), after.getElements()) ? "RPL|" + write_change(before, after) : "";
}

/*static*/std::string CtDeltaEngine::cellChangeAroundData(const int tableOffset, const size_t row, const size_t col, const CtCellContent& before, const CtCellContent& after)
{
    const CtNodeContent pageBefore = from_cell(before), pageAfter = from_cell(after);
    if (!has_same_data(pageBefore.getElements(), pageAfter.getElements())) return "";
    return "CRpl|" + std::to_string(tableOffset) + "|" + std::to_string(row) + "|" + std::to_string(col) + "|" + write_change(pageBefore, pageAfter);
}

/*static*/std::string CtDeltaEngine::objectChangeAroundData(const int offset, const CtWidgetDesc& before, const CtWidgetDesc& after)
{
    const std::vector<CtContentElement> elementsBefore{CtContentElement{before}}, elementsAfter{CtContentElement{after}};
    return has_same_data(elementsBefore, elementsAfter) ? "RPL|" + write_change(offset, elementsBefore, elementsAfter) : "";
}

/*static*/std::string CtDeltaEngine::markUndone(const std::string& deltaData)
{
    return deltaData.empty() ? deltaData : kUndoneMark + deltaData;
}

bool CtDeltaEngine::applyReverse(CtNodeContent& content, const std::string& deltaData)
{
    if (deltaData.empty()) return false;
    if (std::string rest; stripUndoneMark(deltaData, rest)) return applyForward(content, rest);

    try {
        auto lines = splitLines(deltaData);
        if (lines.empty()) return false;

        if (lines.size() == 1) {
            return applySingleReverse(content, lines[0]);
        }

        // Compound: reverse sub-deltas in reverse order
        for (auto it = lines.rbegin(); it != lines.rend(); ++it) {
            if (!applySingleReverse(content, *it)) return false;
        }
        return true;
    }
    catch (const std::exception& e) {
        spdlog::error("CtDeltaEngine::applyReverse: {}", e.what());
        return false;
    }
}

bool CtDeltaEngine::applyForward(CtNodeContent& content, const std::string& deltaData)
{
    if (deltaData.empty()) return false;
    if (std::string rest; stripUndoneMark(deltaData, rest)) return applyReverse(content, rest);

    try {
        auto lines = splitLines(deltaData);
        if (lines.empty()) return false;

        for (const auto& line : lines) {
            if (!applySingleForward(content, line)) return false;
        }
        return true;
    }
    catch (const std::exception& e) {
        spdlog::error("CtDeltaEngine::applyForward: {}", e.what());
        return false;
    }
}

bool CtDeltaEngine::isReplayable(const std::string& deltaData)
{
    if (deltaData.empty()) return false;
    if (std::string rest; stripUndoneMark(deltaData, rest)) return isReplayable(rest);

    auto lines = splitLines(deltaData);
    for (const auto& line : lines) {
        auto parts = splitPipe(line);
        if (parts.empty()) return false;
        const std::string& type = parts[0];
        if (type != "INS" && type != "DEL" && type != "FMT" && type != "RFM" &&
            type != "TED" && type != "WIns" && type != "WMod" &&
            type != "TCel" && type != "CBed" && type != "RCel" &&
            type != "RPL" && type != "CRpl") {
            return false;
        }
    }
    return true;
}

bool CtDeltaEngine::isDrawingDelta(const std::string& deltaData)
{
    if (deltaData.empty()) return false;
    if (std::string rest; stripUndoneMark(deltaData, rest)) return isDrawingDelta(rest);
    auto parts = splitPipe(deltaData);
    if (parts.empty()) return false;
    const std::string& type = parts[0];
    return type == "DSt" || type == "ESt" || type == "RSt" || type == "MSt" || type == "SPr" ||
           type == "ACv" || type == "DCv" || type == "MCv" || type == "RCv" || type == "PCv";
}

bool CtDeltaEngine::applyReverseDrawing(std::vector<CtDrawingCanvas>& canvases, const std::string& deltaData)
{
    if (deltaData.empty()) return false;
    if (std::string rest; stripUndoneMark(deltaData, rest)) return applyForwardDrawing(canvases, rest);
    try {
        return applySingleReverseDrawing(canvases, deltaData);
    }
    catch (const std::exception& e) {
        spdlog::error("CtDeltaEngine::applyReverseDrawing: {}", e.what());
        return false;
    }
}

bool CtDeltaEngine::applyForwardDrawing(std::vector<CtDrawingCanvas>& canvases, const std::string& deltaData)
{
    if (deltaData.empty()) return false;
    if (std::string rest; stripUndoneMark(deltaData, rest)) return applyReverseDrawing(canvases, rest);
    try {
        return applySingleForwardDrawing(canvases, deltaData);
    }
    catch (const std::exception& e) {
        spdlog::error("CtDeltaEngine::applyForwardDrawing: {}", e.what());
        return false;
    }
}

std::string CtDeltaEngine::serializePoints(const std::vector<CtDrawingPoint>& pts)
{
    std::string result;
    for (const auto& p : pts) {
        if (!result.empty()) result += ';';
        result += ct_double_to_str(p.x) + ',' + ct_double_to_str(p.y);
    }
    return result;
}

std::vector<CtDrawingPoint> CtDeltaEngine::deserializePoints(const std::string& data)
{
    std::vector<CtDrawingPoint> pts;
    size_t pos = 0;
    while (pos < data.size()) {
        size_t commaPos = data.find(',', pos);
        if (commaPos == std::string::npos) break;
        size_t semiPos = data.find(';', commaPos);
        if (semiPos == std::string::npos) semiPos = data.size();
        // older versions could write the decimals with a comma too: "1,500000,2,500000"
        if (std::count(data.begin() + pos, data.begin() + semiPos, ',') == 3) commaPos = data.find(',', commaPos + 1);
        double px = ct_double_from_str(data.substr(pos, commaPos - pos));
        double py = ct_double_from_str(data.substr(commaPos + 1, semiPos - commaPos - 1));
        pts.push_back({px, py});
        pos = semiPos + 1;
    }
    return pts;
}

std::string CtDeltaEngine::serializeStroke(const CtDrawingStroke& s)
{
    std::string pts = serializePoints(s.points);
    return s.color + "\t" + ct_double_to_str(s.lineWidth) + "\t" + ct_double_to_str(s.opacity) + "\t"
         + std::to_string(static_cast<int>(s.type)) + "\t" + std::to_string(static_cast<int>(s.lineStyle)) + "\t"
         + (s.filled ? "1" : "0") + "\t" + ct_double_to_str(s.rotation) + "\t"
         + std::to_string(static_cast<int>(s.arrowHead)) + "\t" + std::to_string(static_cast<int>(s.arrowStyle)) + "\t"
         + s.fontFamily + "\t" + ct_double_to_str(s.fontSize) + "\t"
         + Glib::Base64::encode(s.textContent) + "\t" + pts + "\t"
         + s.fillColor + "\t" + ct_double_to_str(s.fontTransform.a) + "\t" + ct_double_to_str(s.fontTransform.b) + "\t"
         + ct_double_to_str(s.fontTransform.c) + "\t" + ct_double_to_str(s.fontTransform.d);
}

CtDrawingStroke CtDeltaEngine::deserializeStroke(const std::string& data)
{
    CtDrawingStroke s;
    std::vector<std::string> fields;
    size_t start = 0;
    while (start <= data.size()) {
        size_t pos = data.find('\t', start);
        if (pos == std::string::npos) {
            fields.push_back(data.substr(start));
            break;
        }
        fields.push_back(data.substr(start, pos - start));
        start = pos + 1;
    }
    if (fields.size() < 13) return s;
    s.color = fields[0];
    s.lineWidth = ct_double_from_str(fields[1]);
    s.opacity = ct_double_from_str(fields[2]);
    s.type = static_cast<CtDrawingElementType>(std::stoi(fields[3]));
    s.lineStyle = static_cast<CtDrawingLineStyle>(std::stoi(fields[4]));
    s.filled = (fields[5] == "1");
    s.rotation = ct_double_from_str(fields[6]);
    s.arrowHead = static_cast<CtDrawingArrowHead>(std::stoi(fields[7]));
    s.arrowStyle = static_cast<CtDrawingArrowStyle>(std::stoi(fields[8]));
    s.fontFamily = fields[9];
    s.fontSize = ct_double_from_str(fields[10]);
    s.textContent = Glib::Base64::decode(fields[11]);
    s.points = CtDeltaEngine::deserializePoints(fields[12]);
    // fill colour and font transform, absent from entries written before they existed
    if (fields.size() >= 18) {
        s.fillColor = fields[13];
        s.fontTransform.a = ct_double_from_str(fields[14]);
        s.fontTransform.b = ct_double_from_str(fields[15]);
        s.fontTransform.c = ct_double_from_str(fields[16]);
        s.fontTransform.d = ct_double_from_str(fields[17]);
    }
    return s;
}

std::string CtDeltaEngine::serializeCanvas(const CtDrawingCanvas& c)
{
    std::string result = ct_double_to_str(c.x) + "\t" + ct_double_to_str(c.y) + "\t"
        + ct_double_to_str(c.width) + "\t" + ct_double_to_str(c.height) + "\t"
        + ct_double_to_str(c.cornerRadius) + "\t" + Glib::Base64::encode(c.name) + "\t"
        + c.bgColor + "\t" + ct_double_to_str(c.bgOpacity) + "\t"
        + (c.showBorderWhenInactive ? "1" : "0") + "\t"
        + std::to_string(c.tsCreation) + "\t" + std::to_string(c.tsLastSave) + "\t"
        + std::to_string(c.strokes.size());
    for (const auto& stroke : c.strokes) {
        result += "\n" + serializeStroke(stroke);
    }
    return result;
}

CtDrawingCanvas CtDeltaEngine::deserializeCanvas(const std::string& data)
{
    CtDrawingCanvas c;
    std::istringstream stream(data);
    std::string headerLine;
    if (!std::getline(stream, headerLine)) return c;

    std::vector<std::string> fields;
    size_t start = 0;
    while (start <= headerLine.size()) {
        size_t pos = headerLine.find('\t', start);
        if (pos == std::string::npos) {
            fields.push_back(headerLine.substr(start));
            break;
        }
        fields.push_back(headerLine.substr(start, pos - start));
        start = pos + 1;
    }
    if (fields.size() < 12) return c;
    c.x = ct_double_from_str(fields[0]);
    c.y = ct_double_from_str(fields[1]);
    c.width = ct_double_from_str(fields[2]);
    c.height = ct_double_from_str(fields[3]);
    c.cornerRadius = ct_double_from_str(fields[4]);
    c.name = Glib::Base64::decode(fields[5]);
    c.bgColor = fields[6];
    c.bgOpacity = ct_double_from_str(fields[7]);
    c.showBorderWhenInactive = (fields[8] == "1");
    c.tsCreation = std::stoll(fields[9]);
    c.tsLastSave = std::stoll(fields[10]);
    size_t numStrokes = std::stoul(fields[11]);

    for (size_t i = 0; i < numStrokes; ++i) {
        std::string strokeLine;
        if (!std::getline(stream, strokeLine)) break;
        c.strokes.push_back(deserializeStroke(strokeLine));
    }
    return c;
}

namespace {

// A character with its formatting, or a widget (which occupies one character)
struct CtDiffUnit {
    gunichar ch{0};
    const std::map<std::string, std::string>* pAttributes{nullptr};
    const CtWidgetDesc* pWidget{nullptr};
};

bool same_widget(const CtWidgetDesc& a, const CtWidgetDesc& b)
{
    if (a.type != b.type or a.contentData != b.contentData or a.tableData != b.tableData or
        a.richTableData != b.richTableData)
    {
        return false;
    }
    // the position follows the anchor, it is not part of the widget
    auto propsA = a.properties;
    auto propsB = b.properties;
    propsA.erase("char_offset");
    propsB.erase("char_offset");
    return propsA == propsB;
}

bool same_unit(const CtDiffUnit& a, const CtDiffUnit& b)
{
    if (a.pWidget or b.pWidget) {
        return a.pWidget and b.pWidget and same_widget(*a.pWidget, *b.pWidget);
    }
    return a.ch == b.ch and *a.pAttributes == *b.pAttributes;
}

void add_span_units(std::vector<CtDiffUnit>& units, const CtTextSpan& span)
{
    for (gunichar ch : span.text) {
        units.push_back(CtDiffUnit{ch, &span.attributes, nullptr});
    }
}

// The changed middle once the common start and end are skipped
CtContentChange diff_units(const std::vector<CtDiffUnit>& before, const std::vector<CtDiffUnit>& after)
{
    const size_t common = std::min(before.size(), after.size());
    size_t prefix{0};
    while (prefix < common and same_unit(before[prefix], after[prefix])) ++prefix;
    if (prefix == before.size() and prefix == after.size()) return CtContentChange{};
    size_t suffix{0};
    while (suffix < before.size() - prefix and suffix < after.size() - prefix and
           same_unit(before[before.size() - 1 - suffix], after[after.size() - 1 - suffix]))
    {
        ++suffix;
    }
    return CtContentChange{static_cast<int>(prefix),
                           static_cast<int>(before.size() - suffix),
                           static_cast<int>(after.size() - suffix)};
}

std::vector<CtDiffUnit> node_units(const CtNodeContent& content)
{
    std::vector<CtDiffUnit> units;
    for (const auto& elem : content.getElements()) {
        if (elem.isTextSpan()) add_span_units(units, elem.textSpan);
        else units.push_back(CtDiffUnit{0, nullptr, &elem.widget});
    }
    return units;
}

std::vector<CtDiffUnit> cell_units(const CtCellContent& cell)
{
    std::vector<CtDiffUnit> units;
    for (const auto& span : cell.textSpans) add_span_units(units, span);
    return units;
}

} // namespace

CtContentChange CtDeltaEngine::changedRange(const CtNodeContent& before, const CtNodeContent& after)
{
    return diff_units(node_units(before), node_units(after));
}

CtContentChange CtDeltaEngine::changedCellRange(const CtCellContent& before, const CtCellContent& after)
{
    const auto beforeUnits = cell_units(before);
    const auto afterUnits = cell_units(after);
    CtContentChange change = diff_units(beforeUnits, afterUnits);
    if (change.start < 0 and not (before.embeddedWidgets == after.embeddedWidgets)) {
        // only the embedded widgets differ, whose place in the text is not tracked here
        change = CtContentChange{0, static_cast<int>(beforeUnits.size()), static_cast<int>(afterUnits.size())};
    }
    return change;
}
