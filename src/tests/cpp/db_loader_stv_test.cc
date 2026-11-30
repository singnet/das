// End-to-end check of truth values (stv) loaded from .metta lines.
// db_loader is a main and can't be called directly, so load_lines() repeats its per-line loop
// (parse, skip invalid lines, set metta_expression, add_atoms) against a real Redis/MongoDB.
// The atoms are then read back to confirm each link keeps only its own stv and invalid stv
// lines are not stored.

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

#include "AtomDBFactory.h"
#include "Link.h"
#include "MettaMapping.h"
#include "MettaParser.h"
#include "MettaParserActions.h"
#include "Node.h"
#include "RedisMongoDB.h"
#include "TestAtomDBJsonConfig.h"
#include "Utils.h"

using namespace atomdb;
using namespace atoms;
using namespace commons;
using namespace metta;
using namespace std;

// Same steps db_loader (src/main/db_loader.cc) runs for each line of a .metta file.
static size_t load_lines(shared_ptr<AtomDB> db, const vector<string>& lines) {
    size_t skipped = 0;
    vector<Atom*> batch;
    vector<shared_ptr<MettaParserActions>> parsed;
    set<string> handles;
    for (const string& line : lines) {
        try {
            auto actions = make_shared<MettaParserActions>();
            if (MettaParser(line, actions).parse(false)) continue;
            parsed.push_back(actions);
            for (const auto& [handle, atom] : actions->handle_to_atom) {
                if (!handles.insert(handle).second) continue;
                if (atom->arity() > 0) {
                    atom->custom_attributes["metta_expression"] =
                        actions->handle_to_metta_expression.at(handle);
                }
                batch.push_back(atom.get());
            }
        } catch (const exception&) {
            skipped++;
        }
    }
    db->add_atoms(batch, true);
    return skipped;
}

TEST(DBLoader, Stv) {
    auto db = AtomDBFactory::create(test_atomdb_json_config("redismongodb", "db_loader_stv_test_"));
    auto redis_mongodb = dynamic_pointer_cast<RedisMongoDB>(db);
    ASSERT_NE(redis_mongodb, nullptr);
    redis_mongodb->drop_all();

    EXPECT_EQ(load_lines(db,
                         {"(Similarity \"human\" \"monkey\" (stv 0.75 0.5))",
                          "(Inheritance \"human\" \"mammal\")",
                          "(OddLink (Similarity \"snake\" \"earthworm\" (stv 0.25 0.625)) (stv 1 0))",
                          "(Similarity \"human\" \"chimp\" (stv 0.75))"}),
              1u);

    auto node = [](const string& name) { return Node(MettaMapping::SYMBOL_NODE_TYPE, name).handle(); };
    auto link = [](const vector<string>& targets) {
        return Link(MettaMapping::EXPRESSION_LINK_TYPE, targets).handle();
    };
    string human_monkey = link({node("Similarity"), node("\"human\""), node("\"monkey\"")});
    string human_mammal = link({node("Inheritance"), node("\"human\""), node("\"mammal\"")});
    string snake_earthworm = link({node("Similarity"), node("\"snake\""), node("\"earthworm\"")});
    string odd_link = link({node("OddLink"), snake_earthworm});
    string human_chimp = link({node("Similarity"), node("\"human\""), node("\"chimp\"")});

    auto stv_equals = [&](const string& handle, double strength, double confidence) {
        auto stv = db->get_atom(handle)->custom_attributes.get<vector<double>>("stv");
        return Utils::epsilon_equals(stv[0], strength) && Utils::epsilon_equals(stv[1], confidence);
    };
    EXPECT_TRUE(stv_equals(human_monkey, 0.75, 0.5));
    EXPECT_TRUE(stv_equals(snake_earthworm, 0.25, 0.625));
    EXPECT_TRUE(stv_equals(odd_link, 1.0, 0.0));

    EXPECT_EQ(db->get_atom(human_monkey)->custom_attributes.get<string>("metta_expression"),
              "(Similarity \"human\" \"monkey\" (stv 0.75 0.5))");
    auto no_stv = db->get_atom(human_mammal)->custom_attributes;
    EXPECT_EQ(no_stv.size(), 1u);
    EXPECT_EQ(no_stv.get<string>("metta_expression"), "(Inheritance \"human\" \"mammal\")");
    EXPECT_FALSE(db->get_atom(node("stv")));
    EXPECT_FALSE(db->get_atom(human_chimp));

    redis_mongodb->drop_all();
}
