#include "Properties.h"

#include <gtest/gtest.h>

#include "Utils.h"
#include "atomdb/AtomDBAPITypes.h"

using namespace std;
using namespace atomdb::atomdb_api_types;
using namespace commons;

TEST(PropertiesTest, InsertAndGetString) {
    Properties map;
    map["foo"] = string("bar");
    const string* value = map.get_ptr<string>("foo");
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(*value, "bar");
}

TEST(PropertiesTest, InsertAndGetLong) {
    Properties map;
    map["num"] = 42L;
    const long* value = map.get_ptr<long>("num");
    ASSERT_NE(value, nullptr);
    EXPECT_EQ(*value, 42L);
}

TEST(PropertiesTest, InsertAndGetDouble) {
    Properties map;
    map["pi"] = 3.14;
    const double* value = map.get_ptr<double>("pi");
    ASSERT_NE(value, nullptr);
    EXPECT_DOUBLE_EQ(*value, 3.14);
}

TEST(PropertiesTest, InsertAndGetBool) {
    Properties map;
    map["flag"] = true;
    const bool* value = map.get_ptr<bool>("flag");
    ASSERT_NE(value, nullptr);
    EXPECT_TRUE(*value);
}

TEST(PropertiesTest, GetWrongTypeReturnsNullptr) {
    Properties map;
    map["foo"] = string("bar");
    const long* value = map.get_ptr<long>("foo");
    EXPECT_EQ(value, nullptr);
}

TEST(PropertiesTest, GetNonexistentKeyReturnsNullptr) {
    Properties map;
    const string* value = map.get_ptr<string>("missing");
    EXPECT_EQ(value, nullptr);
}

TEST(PropertiesTest, ToStringRepresentation) {
    Properties map;
    map["foo"] = string("bar");
    map["num"] = 42L;
    map["uint"] = (unsigned int) 1;
    map["pi"] = 3.14;
    map["flag"] = false;
    string str = map.to_string();
    // Order is guaranteed: flag, foo, num, pi, uint
    EXPECT_EQ(str, "{flag: false, foo: 'bar', num: 42, pi: 3.140000, uint: 1}");
}

TEST(PropertiesTest, Tokenization) {
    Properties map1;
    map1["foo"] = string("bar");
    map1["num"] = 42L;
    map1["uint"] = (unsigned int) 1;
    map1["pi"] = 3.14;
    map1["flag"] = false;
    vector<string> v = map1.tokenize();

    EXPECT_EQ(map1.get<string>("foo"), string("bar"));
    EXPECT_EQ(map1.get<long>("num"), 42L);
    EXPECT_EQ(map1.get<unsigned int>("uint"), (unsigned int) 1);
    EXPECT_EQ(map1.get<double>("pi"), 3.14);
    EXPECT_EQ(map1.get<bool>("flag"), false);

    // Order is guaranteed: flag, foo, num, pi, uint
    EXPECT_EQ(v.size(), 15);
    unsigned int cursor = 0;
    EXPECT_EQ(v[cursor++], "flag");
    EXPECT_EQ(v[cursor++], "bool");
    EXPECT_EQ(v[cursor++], "false");
    EXPECT_EQ(v[cursor++], "foo");
    EXPECT_EQ(v[cursor++], "string");
    EXPECT_EQ(v[cursor++], "bar");
    EXPECT_EQ(v[cursor++], "num");
    EXPECT_EQ(v[cursor++], "long");
    EXPECT_EQ(v[cursor++], "42");
    EXPECT_EQ(v[cursor++], "pi");
    EXPECT_EQ(v[cursor++], "double");
    EXPECT_EQ(v[cursor++], "3.140000");
    EXPECT_EQ(v[cursor++], "uint");
    EXPECT_EQ(v[cursor++], "unsigned_int");
    EXPECT_EQ(v[cursor++], "1");

    Properties map2;
    map2.untokenize(v);

    EXPECT_EQ(map2.get<string>("foo"), string("bar"));
    EXPECT_EQ(map2.get<long>("num"), 42L);
    EXPECT_EQ(map2.get<double>("pi"), 3.14);
    EXPECT_EQ(map2.get<bool>("flag"), false);
    EXPECT_EQ(map2.get<unsigned int>("uint"), (unsigned int) 1);
}

TEST(PropertiesTest, InsertAndGetDoubleVector) {
    Properties map;
    map["stv"] = vector<double>{0.89, 0.56, 0.1};
    auto stv = map.get<vector<double>>("stv");
    ASSERT_EQ(stv.size(), 3u);
    EXPECT_TRUE(Utils::epsilon_equals(stv[0], 0.89));
    EXPECT_TRUE(Utils::epsilon_equals(stv[1], 0.56));
    EXPECT_TRUE(Utils::epsilon_equals(stv[2], 0.1));
    EXPECT_EQ(map.to_string(), "{stv: [0.890000, 0.560000, 0.100000]}");

    vector<string> tokens = map.tokenize();
    EXPECT_EQ(tokens, vector<string>({"stv", "vector", "3", "0.890000", "0.560000", "0.100000"}));
    Properties restored;
    restored.untokenize(tokens);
    stv = restored.get<vector<double>>("stv");
    ASSERT_EQ(stv.size(), 3u);
    EXPECT_TRUE(Utils::epsilon_equals(stv[0], 0.89));
    EXPECT_TRUE(Utils::epsilon_equals(stv[1], 0.56));
    EXPECT_TRUE(Utils::epsilon_equals(stv[2], 0.1));

    EXPECT_THROW(Properties().untokenize({"stv", "vector", "0.89 0.56"}), runtime_error);

    map["stv"] = vector<double>{};
    stv = map.get<vector<double>>("stv");
    ASSERT_EQ(stv.size(), 0u);
    EXPECT_EQ(map.to_string(), "{stv: []}");
    tokens = map.tokenize();
    EXPECT_EQ(tokens, vector<string>({"stv", "vector", "0"}));
    restored.clear();
    restored.untokenize(tokens);
    stv = restored.get<vector<double>>("stv");
    ASSERT_EQ(stv.size(), 0u);

    map["stv"] = vector<double>{0.89};
    stv = map.get<vector<double>>("stv");
    ASSERT_EQ(stv.size(), 1u);
    EXPECT_TRUE(Utils::epsilon_equals(stv[0], 0.89));
    EXPECT_EQ(map.to_string(), "{stv: [0.890000]}");
    tokens = map.tokenize();
    EXPECT_EQ(tokens, vector<string>({"stv", "vector", "1", "0.890000"}));
    restored.clear();
    restored.untokenize(tokens);
    stv = restored.get<vector<double>>("stv");
    ASSERT_EQ(stv.size(), 1u);
    EXPECT_TRUE(Utils::epsilon_equals(stv[0], 0.89));

    map["stv"] = vector<double>{0.0, -1.5, -0.25};
    stv = map.get<vector<double>>("stv");
    ASSERT_EQ(stv.size(), 3u);
    EXPECT_TRUE(Utils::epsilon_equals(stv[0], 0.0));
    EXPECT_TRUE(Utils::epsilon_equals(stv[1], -1.5));
    EXPECT_TRUE(Utils::epsilon_equals(stv[2], -0.25));
    EXPECT_EQ(map.to_string(), "{stv: [0.000000, -1.500000, -0.250000]}");
    tokens = map.tokenize();
    EXPECT_EQ(tokens, vector<string>({"stv", "vector", "3", "0.000000", "-1.500000", "-0.250000"}));
    restored.clear();
    restored.untokenize(tokens);
    stv = restored.get<vector<double>>("stv");
    ASSERT_EQ(stv.size(), 3u);
    EXPECT_TRUE(Utils::epsilon_equals(stv[0], 0.0));
    EXPECT_TRUE(Utils::epsilon_equals(stv[1], -1.5));
    EXPECT_TRUE(Utils::epsilon_equals(stv[2], -0.25));
}
