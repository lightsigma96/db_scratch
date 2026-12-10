#ifndef PLANNER
#define PLANNER

#include "../../catalog_manager/headers/schmea_manager.hpp"
#include "../../storage_manager/headers/access_methods.hpp"
#include "../../storage_manager/headers/insert.hpp"
#include "../../storage_manager/headers/types.hpp"
#include "../../wal/wal.hpp"
#include "types.hpp"
#include <atomic>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace transaction_manager {
class LockManager;
}

namespace planner {

class Operator {
  public:
    Operator() {
    }
    virtual access_methods_types::ScanResult next()  = 0;
    virtual void                             init()  = 0;
    virtual void                             close() = 0;
};

class Index_Scan : public Operator {};

class Seq_scan : public Operator {
  protected:
    access_methods::Access_methods                          &am;
    buffer_manager::buffer_pool                             &buff_pool;
    access_methods::Access_methods::heap_scan                heap_scan;
    std::vector<size_t>                                     &data_size_arr;
    std::vector<access_methods_types::SUPORTED_COLUMN_TYPE> &col_types;
    schema::tables_attrs                                     table_attr;
    transaction_manager::LockManager                        &lock_manager;
    uint8_t                                                 &tid;

  public:
    Seq_scan(const schema::tables_attrs tn, access_methods::Access_methods &access_methods, buffer_manager::buffer_pool &buff_pool,
             std::vector<size_t> &data_size_arr, std::vector<access_methods_types::SUPORTED_COLUMN_TYPE> &col_types, uint8_t &tid,
             transaction_manager::LockManager &lock_manager)
        : am(access_methods), buff_pool(buff_pool), heap_scan(buff_pool), data_size_arr(data_size_arr), col_types(col_types),
          table_attr(tn), lock_manager(lock_manager), tid(tid) {
    }

    void init() override {
    }

    access_methods_types::ScanResult next() override {
        access_methods_types::ScanResult res = heap_scan.scan(data_size_arr, col_types, tid, lock_manager);
        if (res.scan_status == access_methods_types::ERR)
            return {access_methods_types::ERR, std::nullopt};
        if (res.scan_status == access_methods_types::EOP)
            return {access_methods_types::EOP, std::nullopt};
        if (res.scan_status == access_methods_types::EOPs)
            return {access_methods_types::EOPs, std::nullopt};
        return res;
    }

    void close() override {
    }
};

class Filter : public Operator {
  protected:
    parser_types::Predicate                   &predicate;
    size_t                                     search_column = 0;
    access_methods_types::SUPORTED_COLUMN_TYPE col_type;
    schema::tables_attrs                       table_attr;

    access_methods_types::SARG parse_predicate(const access_methods_types::SUPORTED_COLUMN_TYPE &col_type) {
        access_methods_types::SARG ret_sarg;
        if (predicate.op == "==")
            ret_sarg.op = access_methods_types::EQ;
        else if (predicate.op == ">=")
            ret_sarg.op = access_methods_types::GTE;
        else if (predicate.op == "<=")
            ret_sarg.op = access_methods_types::LSE;
        else if (predicate.op == ">")
            ret_sarg.op = access_methods_types::GT;
        else if (predicate.op == "<")
            ret_sarg.op = access_methods_types::LS;
        ret_sarg.col      = predicate.col;
        ret_sarg.constant = convert_correct_type(predicate.value, col_type);
        return ret_sarg;
    }

    access_methods_types::SARG to_match;
    Operator                  &next_op;
    bool                       have_predicate;

    std::optional<bool> match_sarg(const access_methods_types::row_t &res_row, size_t row_no) {
        switch (to_match.op) {
            case access_methods_types::EQ:
                return res_row.row[row_no] == to_match.constant;
            case access_methods_types::GT:
                return res_row.row[row_no] > to_match.constant;
            case access_methods_types::GTE:
                return res_row.row[row_no] >= to_match.constant;
            case access_methods_types::LS:
                return res_row.row[row_no] < to_match.constant;
            case access_methods_types::LSE:
                return res_row.row[row_no] <= to_match.constant;
            default:
                return false;
        }
    }

  public:
    Filter(const schema::tables_attrs tn, Operator &op, bool have_predicate, parser_types::Predicate &predicate)
        : predicate(predicate), next_op(op), table_attr(tn), have_predicate(have_predicate) {
    }

    void init() override {
        if (!have_predicate)
            return;
        bool found = false;
        for (size_t i = 0; i < table_attr.columns.size(); i++) {
            if (table_attr.columns[i].column_name == predicate.col) {
                search_column = i;
                col_type      = table_attr.columns[i].column_type;
                found         = true;
                break;
            }
        }
        if (!found)
            throw std::runtime_error("Column not found");
        to_match = parse_predicate(col_type);
    }

    access_methods_types::ScanResult next() override {
        while (true) {
            access_methods_types::ScanResult res_row = next_op.next();
            if (res_row.scan_status == access_methods_types::EOP || res_row.scan_status == access_methods_types::EOPs)
                return {access_methods_types::EOPs, std::nullopt};
            if (res_row.scan_status == access_methods_types::ERR)
                return {access_methods_types::ERR, std::nullopt};
            if (res_row.scan_result.has_value()) {
                auto *row = std::get_if<access_methods_types::row_t>(&res_row.scan_result.value());
                if (row == nullptr)
                    return {access_methods_types::ERR, std::nullopt};
                if (have_predicate && match_sarg(*row, search_column).value())
                    return res_row;
                if (!have_predicate)
                    return res_row;
            }
        }
    }

    void close() override {
    }
};

class Projection : public Operator {
  protected:
    Operator                 &next_op;
    parser_types::SELECT_AST &ast;
    std::vector<int>          original_idx;
    schema::tables_attrs      table_attr;

  public:
    Projection(schema::tables_attrs tn, Operator &op, parser_types::SELECT_AST &ast) : next_op(op), ast(ast), table_attr(tn) {
    }

    void init() override {
        for (const std::string &to_project_col : ast.cols_name)
            for (size_t i = 0; i < table_attr.columns.size(); i++)
                if (table_attr.columns[i].column_name == to_project_col)
                    original_idx.push_back(i);
    }

    access_methods_types::ScanResult next() override {
        access_methods_types::row_t      projected_row;
        access_methods_types::ScanResult res_row = next_op.next();
        if (res_row.scan_status == access_methods_types::EOP || res_row.scan_status == access_methods_types::EOPs)
            return {res_row.scan_status, std::nullopt};
        if (res_row.scan_status == access_methods_types::ERR)
            return {access_methods_types::ERR, std::nullopt};
        auto *row = std::get_if<access_methods_types::row_t>(&res_row.scan_result.value());
        if (row == nullptr)
            return {access_methods_types::ERR, std::nullopt};
        for (const int &idx : original_idx)
            projected_row.row.push_back(row->row[idx]);
        return {access_methods_types::SUCCESS, projected_row};
    }
    void close() override {
    }
};

class Insert : public Operator {
  private:
    Operator                         *next_op;
    std::vector<size_t>               data_size_arr;
    parser_types::INSERT_AST         &ast;
    access_methods::Access_methods   &am;
    buffer_manager::buffer_pool      &buff_pool;
    index_write::root_struct         &curr_root;
    WAL::WAL                         &wal;
    std::atomic<int>                  curr_row = 0;
    std::vector<heap_page_types::RID> inserted_rids;

  public:
    Insert(schema::tables_attrs &tn, Operator *next_op, parser_types::INSERT_AST &ast, access_methods::Access_methods &am,
           buffer_manager::buffer_pool &buff_pool, index_write::root_struct &curr_root, std::vector<size_t> data_size_arr, WAL::WAL &wal)
        : next_op(next_op), ast(ast), am(am), buff_pool(buff_pool), curr_root(curr_root), wal(wal), data_size_arr(data_size_arr) {
    }

    void init() override {
    }

    access_methods_types::ScanResult next() override {
        access_methods_types::row_t inserted_row;
        if (curr_row < static_cast<int>(ast.values.size())) {
            insert::transaction_result res =
                insert::create_entry(buff_pool, am, ast.values[curr_row], data_size_arr, &curr_root, false, wal);
            inserted_rids.push_back(res.rid);
            curr_row++;
            return {access_methods_types::SUCCESS, inserted_row};
        }
        if (curr_row == static_cast<int>(ast.values.size()))
            return {access_methods_types::EOP, std::nullopt};
        return {access_methods_types::ERR, std::nullopt};
    }

    const std::vector<heap_page_types::RID> &get_inserted_rids() const {
        return inserted_rids;
    }

    void close() override {
    }
};

struct plan_answer {
    std::vector<access_methods_types::row_t> rows;
    bool                                     operation_complete;
    std::vector<heap_page_types::RID>        rids;
};

plan_answer select_plan(buffer_manager::buffer_pool &buff_pool, access_methods::Access_methods &access_methods,
                        schema::schema_manager &sch_man, parser_types::SELECT_AST &ast, std::string schema_name, uint8_t &thread_id,
                        transaction_manager::LockManager &lock_manager);

plan_answer select_plan(buffer_manager::buffer_pool &buff_pool, access_methods::Access_methods &access_methods,
                        schema::schema_manager &sch_man, parser_types::SELECT_AST &ast, std::string schema_name, uint8_t &thread_id,
                        transaction_manager::LockManager &lock_manager);

plan_answer insert_plan(buffer_manager::buffer_pool &buff_pool, access_methods::Access_methods &access_methods,
                        schema::schema_manager &sch_man, parser_types::INSERT_AST &ast, index_write::root_struct &curr_root,
                        std::string schema_name, WAL::WAL &wal);

}; // namespace planner

#endif
