#include <gtest/gtest.h>
#include <set>
#include <vector>

#include "test_helpers.h"

namespace {

template <typename State>
size_t registered_field_count(State& s) {
    size_t count = 0;
    for_each_field(s, [&](auto&) { ++count; });
    return count;
}

void expect_all_fields_size(SimState& s, size_t n) {
    for_each_field(s, [&](auto& field) { EXPECT_EQ(field.size(), n); });
}

}

// --------- FIELD REGISTRY --------- //

// Every member of SimState except the two id counters and the birth registry is a std::vector, and every
// std::vector has the same size regardless of element type. So if a field is added
// to SimState but forgotten in for_each_field, these sizes stop adding up.
TEST(FieldRegistry, EveryPerCellVectorIsRegistered) {
    SimState s;
    const size_t vectors_in_struct = (sizeof(SimState) - 2 * sizeof(uint64_t) - sizeof(BirthRegistry) - sizeof(VitalCounts)) / sizeof(std::vector<float>);
    EXPECT_EQ(registered_field_count(s), vectors_in_struct)
        << "a SimState field is missing from for_each_field (sim_state.h)";
}

// --------- BIRTH --------- //

TEST(AddCell, GrowsEveryFieldAndAssignsFreshIds) {
    SimState s;
    add_cell(s, 0);
    add_cell(s, 0);
    expect_all_fields_size(s, 2);
    EXPECT_EQ(s.cell_id[0], 0u);
    EXPECT_EQ(s.cell_id[1], 1u);
    EXPECT_EQ(s.alive[1], 1);
}

TEST(AddCell, ExpressionIsBornFresh) {
    SimState s;
    add_cell(s, 0);
    for (float v : s.expr[0]) EXPECT_FLOAT_EQ(v, 0.f);
    for (float v : s.expr_next[0]) EXPECT_FLOAT_EQ(v, 0.f);
}

TEST(AddCell, NewCellAfterADeathDoesNotInheritItsSlot) {
    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome());
    s.expr[0].fill(0.9f);
    s.alive[0] = 0;
    remove_dead_cells(s);

    add_cell(s, 0);
    for (float v : s.expr[0]) EXPECT_FLOAT_EQ(v, 0.f);
    EXPECT_EQ(s.cell_id[0], 1u) << "ids are never reused";
}

// --------- DEATH --------- //

TEST(Upkeep, MarksStarvedCellsDeadWithoutRemovingThem) {
    SimState s;
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), 0.05f);
    add_test_cell(s, 0.f, 0.f, make_blank_genome(), 1.f);

    apply_energy_upkeep(s, 0.1f, MetabolismParams{}, 1.f / 60.f);
    expect_all_fields_size(s, 2);
    EXPECT_EQ(s.alive[0], 0);
    EXPECT_EQ(s.alive[1], 1);
}

TEST(RemoveDeadCells, RemovesOnlyDeadAndKeepsFieldsTogether) {
    SimState s;
    for (int k = 0; k < 6; ++k) {
        const size_t i = add_test_cell(s, static_cast<float>(k), 0.f, make_blank_genome());
        s.expr[i][INTERNAL_START] = static_cast<float>(k);
        s.genome[i].bias[0] = static_cast<float>(k);
    }
    s.alive[1] = 0;
    s.alive[2] = 0;
    s.alive[5] = 0;   // dead cell at the end: must not be swapped into a gap

    remove_dead_cells(s);

    expect_all_fields_size(s, 3);
    std::set<uint64_t> ids(s.cell_id.begin(), s.cell_id.end());
    EXPECT_EQ(ids, (std::set<uint64_t>{0, 3, 4}));
    for (size_t i = 0; i < 3; ++i) {
        const float k = static_cast<float>(s.cell_id[i]);   // every field was tagged with its id
        EXPECT_FLOAT_EQ(s.x[i], k);
        EXPECT_FLOAT_EQ(s.expr[i][INTERNAL_START], k) << "expression moved with its cell";
        EXPECT_FLOAT_EQ(s.genome[i].bias[0], k) << "genome moved with its cell";
        EXPECT_EQ(s.alive[i], 1);
    }
}

TEST(RemoveDeadCells, ConsecutiveDeadAtTheEnd) {
    SimState s;
    for (int k = 0; k < 4; ++k) add_cell(s, 0);
    s.alive[2] = 0;
    s.alive[3] = 0;
    remove_dead_cells(s);
    EXPECT_EQ(s.cell_id, (std::vector<uint64_t>{0, 1}));
}

TEST(RemoveDeadCells, HandlesAllDeadAndNoneDead) {
    SimState s;
    for (int k = 0; k < 3; ++k) add_cell(s, 0);
    remove_dead_cells(s);
    expect_all_fields_size(s, 3);

    for (auto& a : s.alive) a = 0;
    remove_dead_cells(s);
    expect_all_fields_size(s, 0);
}

TEST(RemoveCell, SwapAndPopMovesTheLastCellIn) {
    SimState s;
    for (int k = 0; k < 3; ++k) add_test_cell(s, static_cast<float>(k), 0.f, make_blank_genome());
    remove_cell(s, 0);
    expect_all_fields_size(s, 2);
    EXPECT_EQ(s.cell_id[0], 2u);
    EXPECT_FLOAT_EQ(s.x[0], 2.f);
}
