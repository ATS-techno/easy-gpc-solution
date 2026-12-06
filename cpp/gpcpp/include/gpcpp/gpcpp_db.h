// gpcpp_db.h — persistent database for the GPC workstation.
//
// One embedded SQLite file holds everything the workstation produces:
//   projects       one row per project
//   sequence_items imported chromatograms (kind = "std" | "unk")
//   methods        processing methods (calibration curve + standard points)
//   results        computation results (summary + per-row detail)
//   method_points  the standard points of a method
//
// The schema is plain SQL (see schemaSql()) so the same tables can be hosted by
// SQLite, PostgreSQL or anything else later; the page mirrors the same table and
// column names on top of IndexedDB.
#ifndef GPCPP_DB_H
#define GPCPP_DB_H

#include <string>

namespace gpcpp {

// Full DDL for a fresh database (idempotent).
const char* schemaSql();

// Opens (and creates when missing) the database file. Returns false and fills
// err on failure.
bool dbOpen(const std::string& path, std::string& err);
void dbClose();

// JSON API for the database. Same contract as apiHandle(): always answers with
// {"ok":true,...} or {"ok":false,"error":"..."}.
// Commands: db_project_new, db_project_list, db_item_add, db_item_list,
//           db_item_del, db_method_save, db_method_list, db_method_get,
//           db_result_save, db_result_list, db_project_export, db_backup.
// db_backup takes {"cmd":"db_backup","path":<db>,"to":<target file>} and writes a
// consistent snapshot (WAL safe) while the database stays open.
std::string dbApiHandle(const std::string& requestJson);

} // namespace gpcpp

#endif // GPCPP_DB_H
