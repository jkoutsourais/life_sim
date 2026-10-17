#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <raylib.h>
#include "imgui.h"
#include "implot.h"

#include "inspector_panel.h"

namespace {

const Color  pin_world_color[2] = { { 255, 220, 60, 255 }, { 80, 220, 255, 255 } };
const ImU32  pin_ui_color[2]    = { IM_COL32(255, 220, 60, 255), IM_COL32(80, 220, 255, 255) };

const ImU32 col_positive = IM_COL32( 90, 220, 110, 255);
const ImU32 col_negative = IM_COL32(235,  90,  80, 255);
const ImU32 col_canvas   = IM_COL32( 22,  24,  30, 255);
const ImU32 col_text_dim = IM_COL32(150, 150, 160, 255);


// --------- TERM DEFINITIONS (tooltips) --------- //
const char* help_level  = "Expression level, 0..1: how 'on' the gene is right now. For an output gene "
                          "this IS the behaviour (e.g. how hard it thrusts).";
const char* help_weight = "W: strength of the connection from that gene into this one. "
                          "Positive activates, negative represses. Heritable; mutates on reproduction.";
const char* help_push   = "Push = W x level: how much that regulator moves this gene's total this tick.";
const char* help_bias   = "Baseline push the gene gets regardless of inputs. Heritable.";
const char* help_target = "total = bias + all pushes. The total is squashed by a sigmoid (scaled by "
                          "1/sqrt(number of inputs)) into 0..1: the level the gene is heading toward. "
                          "It moves there gradually, at a speed set by its tau.";
const char* help_tau    = "tau: the gene's time constant: roughly the seconds to cover 63% of the gap to "
                          "its target. Small = fast reflex; large = slow, holds memory.";
const char* help_spark  = "Each line is scaled to its own min..max over the window, so small drifts are "
                          "visible. range = min..max; change = newest minus oldest.";


// Small "(?)" after the previous item; hover shows `text`.
void help_marker(const char* text) {
    ImGui::SameLine();
    ImGui::TextDisabled("(?)");
    if (ImGui::BeginItemTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.f);
        ImGui::TextUnformatted(text);
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

// Hover tooltip on the previous item, wrapped.
void item_tooltip(const std::string& text) {
    if (ImGui::BeginItemTooltip()) {
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.f);
        ImGui::TextUnformatted(text.c_str());
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
    }
}

// Table header row whose column titles explain themselves on hover.
void headers_with_help(const char* const* names, const char* const* helps, int count) {
    ImGui::TableNextRow(ImGuiTableRowFlags_Headers);
    for (int c = 0; c < count; ++c) {
        ImGui::TableNextColumn();
        ImGui::TableHeader(names[c]);
        if (helps[c]) item_tooltip(helps[c]);
    }
}


ImU32 with_alpha(ImU32 c, float a) {
    const int alpha = static_cast<int>(std::clamp(a, 0.f, 1.f) * 255.f);
    return (c & ~IM_COL32_A_MASK) | (static_cast<ImU32>(alpha) << IM_COL32_A_SHIFT);
}

// Node fill: brightness = expression level, hue = column (input / internal / output).
ImU32 node_color(int slot, float level) {
    const float l = 0.15f + 0.85f * std::clamp(level, 0.f, 1.f);
    switch (gene_column(slot)) {
        case 0:  return IM_COL32(static_cast<int>(120 * l), static_cast<int>(200 * l), static_cast<int>(255 * l), 255);
        case 2:  return IM_COL32(static_cast<int>(255 * l), static_cast<int>(190 * l), static_cast<int>( 90 * l), 255);
        default: return IM_COL32(static_cast<int>(210 * l), static_cast<int>(140 * l), static_cast<int>(255 * l), 255);
    }
}

bool node_active(const Genome& g, int slot) { return g.node_active[slot]; }

// Role of a column: name, colour (the node hue at full brightness), one-line meaning.
struct Role {
    const char* name;
    ImU32 colour;
    const char* meaning;
};
const Role roles[3] = {
    { "inputs",   IM_COL32(120, 200, 255, 255), "What the cell senses. Set by the world every tick; nothing regulates them." },
    { "internal", IM_COL32(210, 140, 255, 255), "Hidden genes: memory and computation. No direct effect; they regulate other genes." },
    { "outputs",  IM_COL32(255, 190,  90, 255), "What the cell does. Their levels drive behaviour (thrust, photosynthesis, dividing...)." },
};
const char* role_tag[3] = { "input", "internal", "output" };

bool edge_active(const Genome& g, int to, int from) {
    return g.conn_active[conn_index(to, from)] && g.node_active[to] && g.node_active[from];
}

float dist_to_segment(ImVec2 p, ImVec2 a, ImVec2 b) {
    const float vx = b.x - a.x, vy = b.y - a.y;
    const float len2 = vx * vx + vy * vy;
    float t = len2 > 0.f ? ((p.x - a.x) * vx + (p.y - a.y) * vy) / len2 : 0.f;
    t = std::clamp(t, 0.f, 1.f);
    const float dx = p.x - (a.x + t * vx), dy = p.y - (a.y + t * vy);
    return std::sqrt(dx * dx + dy * dy);
}


// --------- A. CELL INFO --------- //

void draw_cell_info(const SimState& s, size_t i, const Simulation& sim) {
    const Genome& g = s.genome[i];
    const uint64_t age = age_ticks(s, i, sim.tick);
    ImGui::Text("energy %.3f   radius %.1f   light %.2f", s.energy[i], s.radius[i], s.current_sun_intensity[i]);
    ImGui::Text("pos (%.0f, %.0f)   vel (%.1f, %.1f)", s.x[i], s.y[i], s.vx[i], s.vy[i]);
    ImGui::Text("age %llu ticks (%.1f s)", static_cast<unsigned long long>(age), age * sim.dt);
    int internal = 0;
    for (int j = INTERNAL_START; j < max_genome_size; ++j) internal += g.node_active[j];
    int connections = 0;
    for (int to = 0; to < max_genome_size; ++to) {
        for (int from = 0; from < max_genome_size; ++from) {
            connections += g.conn_active[conn_index(to, from)] && g.node_active[to] && g.node_active[from];
        }
    }
    ImGui::Text("internal genes %d / %d   connections %d", internal, INTERNAL_COUNT, connections);
    item_tooltip("Internal genes are the hidden ones evolution can switch on/off (inputs and outputs are "
                 "fixed). A new gene starts unwired, so it only pays off once a later mutation connects it.");
    ImGui::Text("photosynthesis capacity %.2f   sex %s", g.photo_capacity, g.sex ? "B" : "A");
    item_tooltip("Heritable ceiling on photosynthesis (0..1). Energy gained per second = "
                 "rate x photosynthesis output x this capacity x light.");
}


// --------- B. LIVE GRN GRAPH --------- //

void draw_grn_graph(const Genome& g, const std::array<float, max_genome_size>& expr, int& focus_gene) {
    const float row_h = 17.f;
    const float node_r = 5.5f;
    const float header_h = 22.f;
    const int max_rows = std::max({ INPUT_COUNT, OUTPUT_COUNT, POS_ID_COUNT + INTERNAL_COUNT });
    const ImVec2 size(ImGui::GetContentRegionAvail().x, header_h + max_rows * row_h + 12.f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const bool canvas_clicked = ImGui::InvisibleButton("grn_canvas", size);   // true on release over it
    const bool canvas_hovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), col_canvas, 4.f);

    const float col_x[3] = { origin.x + 95.f, origin.x + size.x * 0.5f, origin.x + size.x - 110.f };
    auto node_pos = [&](int slot) {
        return ImVec2(col_x[gene_column(slot)], origin.y + header_h + 10.f + gene_row(slot) * row_h);
    };
    const ImVec2 mouse = ImGui::GetMousePos();

    // --------- ROLE BANDS + HEADERS --------- //
    int hovered_header = -1;
    for (int col = 0; col < 3; ++col) {
        draw->AddRectFilled(ImVec2(col_x[col] - 14.f, origin.y + header_h - 2.f),
                            ImVec2(col_x[col] + 14.f, origin.y + size.y - 4.f), with_alpha(roles[col].colour, 0.08f), 6.f);
        const ImVec2 ts = ImGui::CalcTextSize(roles[col].name);
        const ImVec2 at(col_x[col] - ts.x * 0.5f, origin.y + 4.f);
        draw->AddText(at, roles[col].colour, roles[col].name);
        if (canvas_hovered && mouse.x >= at.x && mouse.x <= at.x + ts.x && mouse.y >= at.y && mouse.y <= at.y + ts.y) {
            hovered_header = col;
        }
    }

    // --------- SUB-GROUPS: bracket + label beside a run of rows --------- //
    auto group = [&](int first_slot, int last_slot, const char* label, bool on_left) {
        const ImVec2 a = node_pos(first_slot), b = node_pos(last_slot);
        const float x = on_left ? a.x - 18.f : a.x + 18.f;
        const ImU32 c = IM_COL32(150, 150, 165, 140);
        draw->AddLine(ImVec2(x, a.y - 6.f), ImVec2(x, b.y + 6.f), c);
        const float tick = on_left ? 4.f : -4.f;
        draw->AddLine(ImVec2(x, a.y - 6.f), ImVec2(x + tick, a.y - 6.f), c);
        draw->AddLine(ImVec2(x, b.y + 6.f), ImVec2(x + tick, b.y + 6.f), c);
        const ImVec2 ts = ImGui::CalcTextSize(label);
        const float tx = on_left ? x - 4.f - ts.x : x + 4.f;
        draw->AddText(ImVec2(tx, 0.5f * (a.y + b.y) - ts.y * 0.5f), c, label);
    };
    group(MOTILITY_X, MOTILITY_Y_NEG, "movement", true);
    group(PHOTOSYNTHESIS, OUTPUT_USED_END - 1, "metabolism & reproduction", true);
    group(POS_ID_START, POS_ID_START + POS_ID_COUNT - 1, "positional identity (inactive)", false);

    // edges first so nodes draw on top
    for (int to = OUTPUT_START; to < max_genome_size; ++to) {
        for (int from = 0; from < max_genome_size; ++from) {
            if (!edge_active(g, to, from)) continue;
            const float w = g.W(to, from);
            const ImU32 c = with_alpha(w > 0.f ? col_positive : col_negative, 0.25f + 0.6f * std::min(std::abs(w), 2.f) / 2.f);
            const float thickness = 1.f + std::min(std::abs(w), 2.f);
            if (to == from) {
                const ImVec2 p = node_pos(to);
                draw->AddCircle(ImVec2(p.x + node_r + 3.f, p.y - node_r - 3.f), 4.f, c, 12, thickness);
            } else {
                draw->AddLine(node_pos(from), node_pos(to), c, thickness);
            }
        }
    }

    // nodes + labels; inactive slots ghosted (dormant capacity evolution could switch on)
    int hovered_node = -1;
    for (int slot = 0; slot < max_genome_size; ++slot) {
        const ImVec2 p = node_pos(slot);
        const bool active = node_active(g, slot);
        if (active) {
            draw->AddCircleFilled(p, node_r, node_color(slot, expr[slot]));
            if (slot == focus_gene) draw->AddCircle(p, node_r + 3.f, IM_COL32_WHITE, 16, 1.5f);

            const std::string name = gene_name(slot);
            const ImVec2 ts = ImGui::CalcTextSize(name.c_str());
            const float tx = gene_column(slot) == 0 ? p.x - node_r - 4.f - ts.x : p.x + node_r + 4.f;
            draw->AddText(ImVec2(tx, p.y - ts.y * 0.5f), col_text_dim, name.c_str());
        } else {
            draw->AddCircle(p, node_r - 1.f, IM_COL32(90, 90, 100, 90), 12, 1.f);
        }

        const float dx = mouse.x - p.x, dy = mouse.y - p.y;
        if (canvas_hovered && dx * dx + dy * dy <= (node_r + 3.f) * (node_r + 3.f)) hovered_node = slot;
    }

    // hover: node tooltip (click = explain it), else nearest edge tooltip
    if (hovered_node >= 0) {
        const int s = hovered_node;
        ImGui::BeginTooltip();
        ImGui::PushTextWrapPos(ImGui::GetFontSize() * 28.f);
        const int col = gene_column(s);
        ImGui::TextColored(ImColor(roles[col].colour), "[%s]", role_tag[col]);
        ImGui::SameLine();
        ImGui::Text("%s  (slot %d)", gene_name(s).c_str(), s);
        ImGui::TextDisabled("%s", gene_description(s).c_str());
        if (node_active(g, s)) {
            ImGui::Separator();
            ImGui::Text("level %.3f", expr[s]);
            if (s >= OUTPUT_START) {
                ImGui::Text("bias %+.3f   tau %.2f s", g.bias[s], g.tau[s]);
                ImGui::TextDisabled("click: show its regulators below");
            }
        } else {
            ImGui::TextDisabled("(inactive in this genome)");
        }
        ImGui::PopTextWrapPos();
        ImGui::EndTooltip();
        if (canvas_clicked && node_active(g, s)) focus_gene = s;
    } else if (hovered_header >= 0) {
        ImGui::SetTooltip("%s", roles[hovered_header].meaning);
    } else if (canvas_hovered) {
        for (int to = OUTPUT_START; to < max_genome_size; ++to) {
            for (int from = 0; from < max_genome_size; ++from) {
                if (to == from || !edge_active(g, to, from)) continue;
                if (dist_to_segment(mouse, node_pos(from), node_pos(to)) < 3.f) {
                    ImGui::SetTooltip("%s -> %s\nW = %+.3f", gene_name(from).c_str(), gene_name(to).c_str(), g.W(to, from));
                    to = max_genome_size;   // stop at the first hit
                    break;
                }
            }
        }
    }
}


// --------- C. SPARKLINES --------- //

void draw_sparklines(const Genome& g, const GeneHistory& h, bool paused) {
    if (h.count < 2) {
        if (paused) ImGui::TextDisabled("sim is paused: history records one sample per tick while it runs");
        else        ImGui::TextDisabled("collecting history... (%d / %d ticks)", h.count, GeneHistory::capacity);
        return;
    }
    std::vector<float> values(h.count);
    if (!ImGui::BeginTable("spark", 4, ImGuiTableFlags_SizingStretchProp)) return;
    ImGui::TableSetupColumn("gene", ImGuiTableColumnFlags_WidthFixed, 110.f);
    ImGui::TableSetupColumn("history");
    ImGui::TableSetupColumn("range", ImGuiTableColumnFlags_WidthFixed, 80.f);
    ImGui::TableSetupColumn("change", ImGuiTableColumnFlags_WidthFixed, 50.f);
    const char* names[] = { "gene", "history", "range", "change" };
    const char* helps[] = { nullptr, help_spark, help_spark, help_spark };
    headers_with_help(names, helps, 4);

    for (int slot = 0; slot < max_genome_size; ++slot) {
        if (!node_active(g, slot)) continue;
        for (int k = 0; k < h.count; ++k) values[k] = h.sample(k)[slot];
        const auto [lo_it, hi_it] = std::minmax_element(values.begin(), values.end());
        const float lo = *lo_it, hi = *hi_it;
        const float mid = 0.5f * (lo + hi);
        const float span = std::max(hi - lo, 0.01f);   // floor so float noise isn't blown up
        const float change = values.back() - values.front();
        const bool flat = hi - lo < 0.002f;

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        if (flat) ImGui::TextDisabled("%s", gene_name(slot).c_str());
        else      ImGui::TextUnformatted(gene_name(slot).c_str());
        item_tooltip(gene_description(slot));

        ImGui::TableNextColumn();
        ImGui::PushID(slot);
        ImGui::PlotLines("##s", values.data(), h.count, 0, nullptr, mid - 0.55f * span, mid + 0.55f * span, ImVec2(-1.f, 18.f));
        ImGui::PopID();

        ImGui::TableNextColumn(); ImGui::Text("%.2f..%.2f", lo, hi);
        ImGui::TableNextColumn();
        if (flat) ImGui::TextDisabled("flat");
        else      ImGui::TextColored(ImColor(change >= 0.f ? col_positive : col_negative), "%+.3f", change);
    }
    ImGui::EndTable();
}


// --------- C2. HISTORY PLOT (tabs by category) --------- //

void draw_history_plot(const Genome& g, const GeneHistory& h, GeneCategory category, bool auto_zoom, float dt) {
    if (h.count < 2) {
        ImGui::TextDisabled("collecting history... (%d / %d samples)", h.count, GeneHistory::capacity);
        return;
    }
    // x = seconds ago (newest at 0)
    const float step = h.stride * dt;
    std::vector<float> xs(h.count), ys(h.count);
    for (int k = 0; k < h.count; ++k) xs[k] = -(h.count - 1 - k) * step;

    std::vector<int> genes;
    for (int slot = 0; slot < max_genome_size; ++slot) {
        if (g.node_active[slot] && gene_category(slot) == category) genes.push_back(slot);
    }
    if (genes.empty()) {
        ImGui::TextDisabled("no active genes in this category");
        return;
    }

    if (!ImPlot::BeginPlot("##history", ImVec2(-1.f, 230.f))) return;
    ImPlot::SetupAxes("seconds ago", "level", 0, auto_zoom ? ImPlotAxisFlags_AutoFit : 0);
    ImPlot::SetupAxisLimits(ImAxis_X1, xs.front(), 0.0, ImPlotCond_Always);
    if (!auto_zoom) ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0, 1.0, ImPlotCond_Always);
    ImPlot::SetupLegend(ImPlotLocation_NorthWest, ImPlotLegendFlags_Outside);

    for (int slot : genes) {
        for (int k = 0; k < h.count; ++k) ys[k] = h.sample(k)[slot];
        ImPlot::PlotLine(gene_name(slot).c_str(), xs.data(), ys.data(), h.count);
    }

    // hover: every line's value at the nearest sample
    if (ImPlot::IsPlotHovered()) {
        const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
        const int k = std::clamp(static_cast<int>(std::lround((mouse.x - xs.front()) / step)), 0, h.count - 1);
        ImGui::BeginTooltip();
        ImGui::Text("%.1f s ago", -xs[k]);
        for (int slot : genes) ImGui::Text("%-16s %.3f", gene_name(slot).c_str(), h.sample(k)[slot]);
        ImGui::EndTooltip();
    }
    ImPlot::EndPlot();
}

void draw_history(const Genome& g, InspectorState& insp, int k, bool paused, float dt) {
    ImGui::RadioButton("5 s", &insp.history_window, 0);
    ImGui::SameLine();
    ImGui::RadioButton("1 day", &insp.history_window, 1);
    ImGui::SameLine();
    ImGui::Checkbox("auto-zoom", &insp.history_auto_zoom);
    if (paused) {
        ImGui::SameLine();
        ImGui::TextDisabled("(paused)");
    }

    const GeneHistory& h = insp.history_window == 1 ? insp.history_day[k] : insp.history[k];
    if (!ImGui::BeginTabBar("history_tabs")) return;
    for (int c = 0; c < static_cast<int>(GeneCategory::Count); ++c) {
        const GeneCategory category = static_cast<GeneCategory>(c);
        if (ImGui::BeginTabItem(gene_category_name(category))) {
            draw_history_plot(g, h, category, insp.history_auto_zoom, dt);
            ImGui::EndTabItem();
        }
    }
    if (ImGui::BeginTabItem("all")) {
        draw_sparklines(g, h, paused);
        ImGui::EndTabItem();
    }
    ImGui::EndTabBar();
}


// --------- D. REGULATORS --------- //

void draw_regulators(const Genome& g, const std::array<float, max_genome_size>& expr, int gene) {
    ImGui::Text("%s: level %.3f", gene_name(gene).c_str(), expr[gene]);
    item_tooltip(gene_description(gene));
    help_marker(help_level);
    if (gene < OUTPUT_START) {
        ImGui::TextDisabled("input gene: set by the world each tick, so nothing regulates it");
        return;
    }
    const GeneBreakdown b = explain_gene(g, expr, gene);
    ImGui::Text("heading to %.3f   (total %+.3f)   tau %.2f s", b.target, b.total, g.tau[gene]);
    help_marker(help_target);
    if (b.terms.empty()) ImGui::TextDisabled("no active incoming connections: only the bias drives it");

    if (!ImGui::BeginTable("regulators", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) return;
    ImGui::TableSetupColumn("from");
    ImGui::TableSetupColumn("W");
    ImGui::TableSetupColumn("level");
    ImGui::TableSetupColumn("push");
    const char* names[] = { "from", "W", "level", "push" };
    const char* helps[] = { "The regulating gene. Hover a name for what it is.", help_weight, help_level, help_push };
    headers_with_help(names, helps, 4);
    for (const Contribution& c : b.terms) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn(); ImGui::TextUnformatted(gene_name(c.source).c_str());
        item_tooltip(gene_description(c.source));
        ImGui::TableNextColumn(); ImGui::Text("%+.2f", c.weight);
        ImGui::TableNextColumn(); ImGui::Text("%.2f", c.level);
        ImGui::TableNextColumn(); ImGui::TextColored(ImColor(c.term >= 0.f ? col_positive : col_negative), "%+.3f", c.term);
    }
    ImGui::TableNextRow();
    ImGui::TableNextColumn(); ImGui::TextUnformatted("bias");
    item_tooltip(help_bias);
    ImGui::TableNextColumn();
    ImGui::TableNextColumn();
    ImGui::TableNextColumn(); ImGui::TextColored(ImColor(b.bias >= 0.f ? col_positive : col_negative), "%+.3f", b.bias);
    ImGui::EndTable();
}


// --------- E. WEIGHT-MATRIX HEATMAP --------- //

void draw_heatmap(const Genome& g) {
    const float cell = std::clamp(std::floor(ImGui::GetContentRegionAvail().x / max_genome_size), 4.f, 9.f);
    const ImVec2 size(cell * max_genome_size, cell * max_genome_size);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("heatmap", size);
    const bool hovered = ImGui::IsItemHovered();
    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), col_canvas);

    for (int to = 0; to < max_genome_size; ++to) {
        for (int from = 0; from < max_genome_size; ++from) {
            const float w = g.W(to, from);
            const float m = std::min(std::abs(w), 2.f) / 2.f;
            const float alpha = edge_active(g, to, from) ? 0.25f + 0.75f * m : 0.12f * m;   // dormant weights dimmed
            const ImVec2 a(origin.x + from * cell, origin.y + to * cell);
            draw->AddRectFilled(a, ImVec2(a.x + cell - 1.f, a.y + cell - 1.f), with_alpha(w >= 0.f ? col_positive : col_negative, alpha));
        }
    }
    // block boundaries: inputs | outputs | POS_ID | internal
    for (int b : { OUTPUT_START, POS_ID_START, INTERNAL_START }) {
        const float p = b * cell;
        draw->AddLine(ImVec2(origin.x + p, origin.y), ImVec2(origin.x + p, origin.y + size.y), IM_COL32(200, 200, 200, 90));
        draw->AddLine(ImVec2(origin.x, origin.y + p), ImVec2(origin.x + size.x, origin.y + p), IM_COL32(200, 200, 200, 90));
    }

    if (hovered) {
        const ImVec2 m = ImGui::GetMousePos();
        const int from = std::clamp(static_cast<int>((m.x - origin.x) / cell), 0, max_genome_size - 1);
        const int to = std::clamp(static_cast<int>((m.y - origin.y) / cell), 0, max_genome_size - 1);
        ImGui::SetTooltip("%s <- %s\nW = %+.3f (%s)", gene_name(to).c_str(), gene_name(from).c_str(), g.W(to, from),
                          edge_active(g, to, from) ? "active" : "dormant");
    }
    ImGui::TextDisabled("rows = target gene, columns = source; lines split in | out | pos_id | internal");
}

}


// --------- SELECTION --------- //

void inspector_click(InspectorState& insp, const SimState& state, uint64_t tick, float wx, float wy, bool compare) {
    const int k = choose_pin(compare, insp.pins[0].id.has_value());
    const std::optional<uint64_t> id = pick_cell(state, wx, wy);
    if (!id) {
        insp.pins[k].clear();
        return;
    }
    insp.pins[k].select(*id);
    insp.pins[k].update(state, tick);
    insp.history[k].track(*id);
    insp.history_day[k].track(*id);
}

void inspector_after_tick(InspectorState& insp, const SimState& state, uint64_t tick) {
    for (int k = 0; k < 2; ++k) {
        Selection& pin = insp.pins[k];
        if (!pin.id) continue;
        pin.update(state, tick);
        if (pin.index) {
            insp.history[k].offer(state.expr[*pin.index]);
            insp.history_day[k].offer(state.expr[*pin.index]);
        }
    }
}


// Family mask for the renderer: rebuilt each frame from the primary pin.
const std::vector<uint8_t>* inspector_family(InspectorState& insp, const SimState& state) {
    if (!insp.highlight_family || !insp.pins[0].index) {
        insp.family.clear();
        return nullptr;
    }
    insp.family = family_mask(state, *insp.pins[0].id, insp.family_generations);
    return &insp.family;
}


// --------- F. WORLD OVERLAY --------- //

void draw_inspector_world(const InspectorState& insp, const SimState& state) {
    for (int k = 0; k < 2; ++k) {
        const Selection& pin = insp.pins[k];
        if (!pin.index) continue;
        const size_t i = *pin.index;
        const Vector2 c = { state.x[i], state.y[i] };
        const float r = state.radius[i];
        DrawCircleLinesV(c, r + 3.f, pin_world_color[k]);
        DrawCircleLinesV(c, r + 4.f, pin_world_color[k]);

        // thrust arrow: overdamped motion means velocity points along the GRN's thrust
        const float speed = std::sqrt(state.vx[i] * state.vx[i] + state.vy[i] * state.vy[i]);
        if (speed < 1e-3f) continue;
        const float len = r + std::min(speed * 0.4f, 80.f);
        const Vector2 dir = { state.vx[i] / speed, state.vy[i] / speed };
        const Vector2 tip = { c.x + dir.x * len, c.y + dir.y * len };
        DrawLineEx(c, tip, 2.f, pin_world_color[k]);
        const Vector2 side = { -dir.y * 5.f, dir.x * 5.f };
        DrawTriangle(tip, { tip.x - dir.x * 9.f - side.x, tip.y - dir.y * 9.f - side.y },
                          { tip.x - dir.x * 9.f + side.x, tip.y - dir.y * 9.f + side.y }, pin_world_color[k]);
    }
}


// --------- PANELS --------- //

void draw_inspector_panels(InspectorState& insp, const Simulation& sim) {
    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float panel_w = 420.f;
    insp.focused_pin = -1;

    for (int k = 0; k < 2; ++k) {
        Selection& pin = insp.pins[k];
        if (!pin.id) continue;

        // G: compare panel sits left of the primary
        ImGui::SetNextWindowPos(ImVec2(display.x - (panel_w + 10.f) * (k + 1), 10.f), ImGuiCond_FirstUseEver);
        ImGui::SetNextWindowSize(ImVec2(panel_w, display.y * 0.8f), ImGuiCond_FirstUseEver);

        char title[96];
        std::snprintf(title, sizeof(title), "%s cell %llu###pin%d", k == 0 ? "inspect" : "compare",
                      static_cast<unsigned long long>(*pin.id), k);
        bool open = true;
        ImGui::PushStyleColor(ImGuiCol_TitleBgActive, with_alpha(pin_ui_color[k], 0.45f));
        const bool visible = ImGui::Begin(title, &open);
        ImGui::PopStyleColor();
        if (ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows)) insp.focused_pin = k;
        if (!open) {
            pin.clear();
            if (k == 0) insp.follow = false;
            ImGui::End();
            continue;
        }
        if (!visible) {
            ImGui::End();
            continue;
        }

        // H: death keeps the panel, says when
        if (!pin.index) {
            ImGui::TextColored(ImVec4(1.f, 0.4f, 0.35f, 1.f), "died at tick %llu",
                               static_cast<unsigned long long>(pin.died_at_tick.value_or(sim.tick)));
            ImGui::TextDisabled("click another cell, or close this panel");
            ImGui::End();
            continue;
        }

        const size_t i = *pin.index;
        const Genome& g = sim.state.genome[i];
        const std::array<float, max_genome_size>& expr = sim.state.expr[i];

        draw_cell_info(sim.state, i, sim);
        if (k == 0) {
            ImGui::Checkbox("follow with camera", &insp.follow);
            ImGui::SameLine();
            ImGui::Checkbox("highlight family", &insp.highlight_family);
            if (insp.highlight_family) {
                ImGui::SetNextItemWidth(160.f);
                ImGui::SliderInt("generations back", &insp.family_generations, 0, 20);
                int relatives = 0;
                for (uint8_t f : insp.family) relatives += f;
                ImGui::SameLine();
                ImGui::TextDisabled("%d living", relatives);
                item_tooltip("Everyone descended from this cell's ancestor that many generations up its "
                             "primary line (its dividing parent, or the fitter parent of a sexual birth). "
                             "0 = this cell and its descendants; 1 adds siblings; more widens to the clan.");
            }
        }
        else        ImGui::TextDisabled("shift+click another cell to swap the comparison");
        ImGui::SameLine();
        ImGui::TextDisabled("   E: close");

        ImGui::SeparatorText("network");
        draw_grn_graph(g, expr, insp.focus_gene[k]);

        const std::string regulators_title = "regulators of " + gene_name(insp.focus_gene[k]) + "###regulators";
        if (ImGui::CollapsingHeader(regulators_title.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
            draw_regulators(g, expr, insp.focus_gene[k]);
        }
        if (ImGui::CollapsingHeader("history###history")) {
            draw_history(g, insp, k, sim.paused, sim.dt);
        }
        if (ImGui::CollapsingHeader("weight matrix")) {
            draw_heatmap(g);
        }
        ImGui::End();
    }
}
