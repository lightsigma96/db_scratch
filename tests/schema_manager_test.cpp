#include "../src/catalog_manager/headers/schmea_manager.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {

class SchemaManagerTest : public testing::Test {
  protected:
    std::filesystem::path temporary_directory;
    std::filesystem::path schema_file;

    void SetUp() override {
        const auto suffix = std::chrono::steady_clock::now().time_since_epoch().count();
        temporary_directory =
            std::filesystem::temp_directory_path() / ("db_scratch_schema_manager_" + std::to_string(suffix));
        std::filesystem::create_directories(temporary_directory);
        schema_file = temporary_directory / "schema_file.bin";
    }

    void TearDown() override {
        std::filesystem::remove_all(temporary_directory);
    }

    static parser_types::CREATE_TABLE_AST make_table(
        const std::string &table_name,
        const std::vector<std::pair<std::string, access_methods_types::SUPORTED_COLUMN_TYPE>> &columns) {
        parser_types::CREATE_TABLE_AST ast;
        ast.table_name = table_name;
        ast.columns.resize(columns.size());

        for (std::size_t i = 0; i < columns.size(); ++i) {
            ast.columns[i].column_name = columns[i].first;
            ast.columns[i].column_type = columns[i].second;
        }

        return ast;
    }

    static uint8_t read_first_byte(const std::filesystem::path &path) {
        std::ifstream file(path, std::ios::binary);
        uint8_t       byte = 0;
        file.read(reinterpret_cast<char *>(&byte), sizeof(byte));
        EXPECT_TRUE(file);
        return byte;
    }

    static uint16_t read_u16_at(const std::filesystem::path &path, std::streamoff offset) {
        std::ifstream file(path, std::ios::binary);
        file.seekg(offset);
        uint16_t value = 0;
        file.read(reinterpret_cast<char *>(&value), sizeof(value));
        EXPECT_TRUE(file);
        return value;
    }
};

TEST_F(SchemaManagerTest, RoundTripsShortSchemaAndTableNames) {
    {
        schema::schema_manager manager(schema_file);

        parser_types::SCHEMA_AST schema_ast;
        schema_ast.schmea_name = "s1";
        manager.create_schema(schema_ast);

        auto table_ast = make_table("users", {{"id", access_methods_types::INTEGER}, {"name", access_methods_types::STRING}});
        manager.schema_create_table("s1", table_ast);
    }

    /* A short string size is stored in a single byte. "s1" has length 2. */
    EXPECT_EQ(read_first_byte(schema_file), 2u);

    schema::schema_manager manager(schema_file);

    auto found_table = manager.entity_find(schema::TABLE, "users", "s1");
    ASSERT_TRUE(found_table.has_value());
    ASSERT_FALSE(found_table->empty());

    auto *table = std::get_if<schema::tables_attrs>(&found_table->front());
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(table->table_name, "users");
    ASSERT_EQ(table->columns.size(), 2u);
    EXPECT_EQ(table->columns[0].column_name, "id");
    EXPECT_EQ(table->columns[0].column_type, access_methods_types::INTEGER);
    EXPECT_EQ(table->columns[1].column_name, "name");
    EXPECT_EQ(table->columns[1].column_type, access_methods_types::STRING);
}

TEST_F(SchemaManagerTest, RoundTripsExtendedSchemaTableAndColumnNames) {
    const std::string long_schema_name(300, 's');
    const std::string long_table_name(300, 't');
    const std::string long_column_name(300, 'c');

    {
        schema::schema_manager manager(schema_file);

        parser_types::SCHEMA_AST schema_ast;
        schema_ast.schmea_name = long_schema_name;
        manager.create_schema(schema_ast);

        auto table_ast = make_table(long_table_name, {{long_column_name, access_methods_types::INTEGER}});
        manager.schema_create_table(long_schema_name, table_ast);
    }

    /* Lengths >= 255 use 0xFF followed by a 16-bit size. */
    EXPECT_EQ(read_first_byte(schema_file), 0xFFu);
    EXPECT_EQ(read_u16_at(schema_file, 1), static_cast<uint16_t>(long_schema_name.size()));

    schema::schema_manager manager(schema_file);

    auto found_table = manager.entity_find(schema::TABLE, long_table_name, long_schema_name);
    ASSERT_TRUE(found_table.has_value());
    ASSERT_FALSE(found_table->empty());

    auto *table = std::get_if<schema::tables_attrs>(&found_table->front());
    ASSERT_NE(table, nullptr);
    EXPECT_EQ(table->table_name, long_table_name);
    ASSERT_EQ(table->columns.size(), 1u);
    EXPECT_EQ(table->columns[0].column_name, long_column_name);
    EXPECT_EQ(table->columns[0].column_type, access_methods_types::INTEGER);
}

} // namespace
