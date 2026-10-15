#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>
#include <raylib.h>
#include "imgui.h"

#include "inspector_panel.h"

namespace {

const Color  pin_world_color[2] = { { 255, 220, 60, 255 }, { 80, 220, 255, 255 } };
const ImU32  pin_ui_color[2]    = { IM_COL32(255, 220, 60, 255), IM_COL32(80, 220, 255, 255) };

const ImU32 col_positive = IM_COL32( 90, 220, 110, 255);
const ImU32 col_negative = IM_COL32(235,  90,  80, 255);
const ImU32 col_canvas   = IM_COL32( 22,  24,  30, 255);
const ImU32 col_text_dim = IM_COL32(150, 150, 160, 255);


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
    ImGui::Text("genes %zu / %d active   connections %zu", g.node_active.count(), max_genome_size, g.conn_active.count());
}


// --------- B. LIVE GRN GRAPH --------- //

void draw_grn_graph(const Genome& g, const std::array<float, max_genome_size>& expr, int& focus_gene) {
    const float row_h = 17.f;
    const float node_r = 5.5f;
    const int max_rows = std::max({ INPUT_COUNT, OUTPUT_COUNT, POS_ID_COUNT + INTERNAL_COUNT });
    const ImVec2 size(ImGui::GetContentRegionAvail().x, max_rows * row_h + 12.f);
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("grn_canvas", size);
    const bool canvas_hovered = ImGui::IsItemHovered();
    const bool canvas_clicked = ImGui::IsItemClicked(ImGuiMouseButton_Left);

    ImDrawList* draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(origin, ImVec2(origin.x + size.x, origin.y + size.y), col_canvas, 4.f);

    const float col_x[3] = { origin.x + 95.f, origin.x + size.x * 0.5f, origin.x + size.x - 110.f };
    auto node_pos = [&](int slot) {
        return ImVec2(col_x[gene_column(slot)], origin.y + 10.f + gene_row(slot) * row_h);
    };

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
    const ImVec2 mouse = ImGui::GetMousePos();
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
        ImGui::Text("%s  (slot %d)", gene_name(s).c_str(), s);
        if (node_active(g, s)) {
            ImGui::Text("level %.3f", expr[s]);
            if (s >= OUTPUT_START) ImGui::Text("bias %.3f   tau %.3f s", g.bias[s], g.tau[s]);
            else                   ImGui::TextUnformatted("input (clamped from the world)");
            ImGui::TextDisabled("click: explain this gene");
        } else {
            ImGui::TextDisabled("inactive");
        }
        ImGui::EndTooltip();
        if (canvas_clicked && node_active(g, s)) focus_gene = s;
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

void draw_sparklines(const Genome& g, const GeneHistory& h) {
    if (h.count < 2) {
        ImGui::TextDisabled("collecting history...");
        return;
    }
    std::vector<float> values(h.count);
    if (!ImGui::BeginTable("spark", 3, ImGuiTableFlags_SizingStretchProp)) return;
    ImGui::TableSetupColumn("gene", ImGuiTableColumnFlags_WidthFixed, 110.f);
    ImGui::TableSetupColumn("history");
    ImGui::TableSetupColumn("now", ImGuiTableColumnFlags_WidthFixed, 45.f);
    for (int slot = 0; slot < max_genome_size; ++slot) {
        if (!node_active(g, slot)) continue;
        for (int k = 0; k < h.count; ++k) values[k] = h.sample(k)[slot];

        ImGui::TableNextRow();
        ImGui::TableNextColumn(); ImGui::TextUnformatted(gene_name(slot).c_str());
        ImGui::TableNextColumn();
        ImGui::PushID(slot);
        ImGui::PlotLines("##s", values.data(), h.count, 0, nullptr, 0.f, 1.f, ImVec2(-1.f, 16.f));
        ImGui::PopID();
        ImGui::TableNextColumn(); ImGui::Text("%.2f", values.back());
    }
    ImGui::EndTable();
}


// --------- D. "WHY IS THIS GENE HIGH?" --------- //

void draw_breakdown(const Genome& g, const std::array<float, max_genome_size>& expr, int gene) {
    ImGui::Text("%s: level %.3f", gene_name(gene).c_str(), expr[gene]);
    if (gene < OUTPUT_START) {
        ImGui::TextDisabled("input gene: clamped from the world, no regulators");
        return;
    }
    const GeneBreakdown b = explain_gene(g, expr, gene);
    ImGui::Text("heading to %.3f   (total %+.3f -> sigmoid)", b.target, b.total);

    if (!ImGui::BeginTable("why", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) return;
    ImGui::TableSetupColumn("from");
    ImGui::TableSetupColumn("W");
    ImGui::TableSetupColumn("level");
    ImGui::TableSetupColumn("push");
    ImGui::TableHeadersRow();
    for (const Contribution& c : b.terms) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn(); ImGui::TextUnformatted(gene_name(c.source).c_str());
        ImGui::TableNextColumn(); ImGui::Text("%+.2f", c.weight);
        ImGui::TableNextColumn(); ImGui::Text("%.2f", c.level);
        ImGui::TableNextColumn(); ImGui::TextColored(ImColor(c.term >= 0.f ? col_positive : col_negative), "%+.3f", c.term);
    }
    ImGui::TableNextRow();
    ImGui::TableNextColumn(); ImGui::TextUnformatted("bias");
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
    const int k = compare ? 1 : 0;
    const std::optional<uint64_t> id = pick_cell(state, wx, wy);
    if (!id) {
        insp.pins[k].clear();
        return;
    }
    insp.pins[k].select(*id);
    insp.pins[k].update(state, tick);
    insp.history[k].track(*id);
}

void inspector_after_tick(InspectorState& insp, const SimState& state, uint64_t tick) {
    for (int k = 0; k < 2; ++k) {
        Selection& pin = insp.pins[k];
        if (!pin.id) continue;
        pin.update(state, tick);
        if (pin.index) insp.history[k].push(state.expr[*pin.index]);
    }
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
        if (k == 0) ImGui::Checkbox("follow with camera", &insp.follow);
        else        ImGui::TextDisabled("shift+click another cell to repin");

        ImGui::SeparatorText("network");
        draw_grn_graph(g, expr, insp.focus_gene[k]);

        if (ImGui::CollapsingHeader("why is this gene high?", ImGuiTreeNodeFlags_DefaultOpen)) {
            draw_breakdown(g, expr, insp.focus_gene[k]);
        }
        if (ImGui::CollapsingHeader("history (last 300 ticks)")) {
            draw_sparklines(g, insp.history[k]);
        }
        if (ImGui::CollapsingHeader("weight matrix")) {
            draw_heatmap(g);
        }
        ImGui::End();
    }
}
