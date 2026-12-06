// gpcpp_db.cpp — SQLite backed store for projects, sequence data, methods and results.
#include "gpcpp/gpcpp_db.h"

#include "gpcpp/gpcpp_json.h"

#include "sqlite3.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace gpcpp {

const char* schemaSql() {
    return
        "PRAGMA journal_mode=WAL;"
        "CREATE TABLE IF NOT EXISTS projects("
        "  id TEXT PRIMARY KEY,"
        "  name TEXT NOT NULL,"
        "  created_at TEXT NOT NULL,"
        "  updated_at TEXT NOT NULL,"
        "  meta TEXT);"
        "CREATE TABLE IF NOT EXISTS sequence_items("
        "  id TEXT PRIMARY KEY,"
        "  project_id TEXT NOT NULL,"
        "  kind TEXT NOT NULL,"
        "  name TEXT NOT NULL,"
        "  t0 REAL,"
        "  t1 REAL,"
        "  npoints INTEGER,"
        "  payload TEXT,"
        "  added_at TEXT NOT NULL);"
        "CREATE INDEX IF NOT EXISTS ix_items_project ON sequence_items(project_id, kind);"
        "CREATE TABLE IF NOT EXISTS methods("
        "  id TEXT PRIMARY KEY,"
        "  project_id TEXT,"
        "  name TEXT NOT NULL,"
        "  cal_type INTEGER NOT NULL,"
        "  deg INTEGER NOT NULL,"
        "  coef TEXT NOT NULL,"
        "  r REAL,"
        "  r2 REAL,"
        "  std_count INTEGER NOT NULL,"
        "  created_at TEXT NOT NULL,"
        "  updated_at TEXT NOT NULL);"
        "CREATE INDEX IF NOT EXISTS ix_methods_project ON methods(project_id, name);"
        "CREATE TABLE IF NOT EXISTS method_points("
        "  method_id TEXT NOT NULL,"
        "  idx INTEGER NOT NULL,"
        "  tr REAL NOT NULL,"
        "  mw REAL NOT NULL,"
        "  label TEXT,"
        "  PRIMARY KEY(method_id, idx));"
        "CREATE TABLE IF NOT EXISTS results("
        "  id TEXT PRIMARY KEY,"
        "  project_id TEXT NOT NULL,"
        "  method_id TEXT,"
        "  sample_item_id TEXT,"
        "  sample_name TEXT,"
        "  created_at TEXT NOT NULL,"
        "  summary TEXT);"
        "CREATE INDEX IF NOT EXISTS ix_results_project ON results(project_id);"
        "CREATE TABLE IF NOT EXISTS result_rows("
        "  result_id TEXT NOT NULL,"
        "  kind TEXT NOT NULL,"
        "  idx INTEGER NOT NULL,"
        "  data TEXT NOT NULL,"
        "  PRIMARY KEY(result_id, kind, idx));";
}

namespace {

sqlite3* g_db = nullptr;

std::string nowIso() {
    const std::chrono::system_clock::time_point tp = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(tp);
    char buf[32];
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tmv);
    return std::string(buf);
}

std::string newId(const char* prefix) {
    static unsigned long counter = 0;
    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
    char buf[64];
    std::snprintf(buf, sizeof(buf), "%s_%llx%04lx", prefix,
                  static_cast<unsigned long long>(us), ++counter & 0xffff);
    return std::string(buf);
}

std::string esc(const std::string& s) {
    std::string out;
    gpcjson::writeEscaped(out, s);
    return out;
}

bool exec(const std::string& sql, std::string& err) {
    char* msg = nullptr;
    if (sqlite3_exec(g_db, sql.c_str(), nullptr, nullptr, &msg) != SQLITE_OK) {
        err = msg ? msg : "sqlite error";
        if (msg) sqlite3_free(msg);
        return false;
    }
    return true;
}

// Small helpers around prepared statements.
class Stmt {
public:
    explicit Stmt(const std::string& sql) : sql_(sql) {}
    ~Stmt() { if (st_) sqlite3_finalize(st_); }
    bool prepare(std::string& err) {
        if (sqlite3_prepare_v2(g_db, sql_.c_str(), -1, &st_, nullptr) != SQLITE_OK) {
            err = sqlite3_errmsg(g_db);
            return false;
        }
        return true;
    }
    void bindText(int i, const std::string& v) { sqlite3_bind_text(st_, i, v.c_str(), -1, SQLITE_TRANSIENT); }
    void bindDouble(int i, double v) { sqlite3_bind_double(st_, i, v); }
    void bindInt(int i, int v) { sqlite3_bind_int(st_, i, v); }
    void bindNull(int i) { sqlite3_bind_null(st_, i); }
    void reset() { if (st_) { sqlite3_reset(st_); sqlite3_clear_bindings(st_); } }
    // stepRow: true while rows are available (SELECT).
    bool stepRow() { return sqlite3_step(st_) == SQLITE_ROW; }
    // execDone: true when the statement finished (INSERT/UPDATE/DELETE).
    bool execDone() { const int rc = sqlite3_step(st_); return rc == SQLITE_DONE || rc == SQLITE_ROW; }
    std::string colText(int i) { const unsigned char* p = sqlite3_column_text(st_, i); return p ? std::string(reinterpret_cast<const char*>(p)) : std::string(); }
    double colDouble(int i) { return sqlite3_column_double(st_, i); }
    int colInt(int i) { return sqlite3_column_int(st_, i); }
    bool colIsNull(int i) { return sqlite3_column_type(st_, i) == SQLITE_NULL; }
private:
    std::string sql_;
    sqlite3_stmt* st_ = nullptr;
};

std::string fail(const std::string& msg) {
    return std::string("{\"ok\":false,\"error\":") + esc(msg) + "}";
}
std::string ok(const std::string& body) {
    return std::string("{\"ok\":true,") + body + "}";
}

} // namespace

bool dbOpen(const std::string& path, std::string& err) {
    dbClose();
    if (sqlite3_open(path.c_str(), &g_db) != SQLITE_OK) {
        err = g_db ? sqlite3_errmsg(g_db) : "cannot open database";
        dbClose();
        return false;
    }
    if (!exec(schemaSql(), err)) {
        dbClose();
        return false;
    }
    return true;
}

void dbClose() {
    if (g_db) {
        sqlite3_close(g_db);
        g_db = nullptr;
    }
}

namespace {

bool ensureDb(const gpcjson::ValuePtr& req, std::string& err) {
    if (g_db) return true;
    const std::string path = req->at("path")->asStr();
    if (path.empty()) {
        err = "database not open (send db_open with a path)";
        return false;
    }
    return dbOpen(path, err);
}

std::string cmdProjectNew(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    std::string id = req->at("id")->asStr();
    if (id.empty()) id = newId("prj");
    const std::string now = nowIso();
    Stmt st("INSERT INTO projects(id,name,created_at,updated_at,meta) VALUES(?,?,?,?,?)");
    if (!st.prepare(err)) return fail(err);
    st.bindText(1, id);
    st.bindText(2, req->at("name")->asStr("未命名工程"));
    st.bindText(3, now);
    st.bindText(4, now);
    st.bindText(5, gpcjson::dump(req->at("meta"), 0));
    if (!st.execDone()) return fail(sqlite3_errmsg(g_db));
    return ok("\"id\":" + esc(id) + ",\"created_at\":" + esc(now));
}

std::string cmdProjectList() {
    std::string err;
    Stmt st("SELECT id,name,created_at,updated_at FROM projects ORDER BY created_at");
    if (!st.prepare(err)) return fail(err);
    std::string out = "[";
    bool first = true;
    while (st.stepRow()) {
        if (!first) out += ",";
        first = false;
        out += "{\"id\":" + esc(st.colText(0)) + ",\"name\":" + esc(st.colText(1)) +
               ",\"created_at\":" + esc(st.colText(2)) + ",\"updated_at\":" + esc(st.colText(3)) + "}";
    }
    return ok("\"projects\":" + out + "]");
}

std::string cmdItemAdd(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string id = newId("itm");
    Stmt st("INSERT INTO sequence_items(id,project_id,kind,name,t0,t1,npoints,payload,added_at)"
            " VALUES(?,?,?,?,?,?,?,?,?)");
    if (!st.prepare(err)) return fail(err);
    const gpcjson::ValuePtr& pt = req->at("points");
    double t0 = req->at("t0")->asNum(0.0);
    double t1 = req->at("t1")->asNum(0.0);
    if (pt->type == gpcjson::Value::Arr && !pt->arr.empty()) {
        t0 = pt->arr.front()->arr[0]->asNum(0.0);
        t1 = pt->arr.back()->arr[0]->asNum(0.0);
    }
    st.bindText(1, id);
    st.bindText(2, req->at("project_id")->asStr());
    st.bindText(3, req->at("kind")->asStr("unk"));
    st.bindText(4, req->at("name")->asStr("未命名"));
    st.bindDouble(5, t0);
    st.bindDouble(6, t1);
    st.bindInt(7, static_cast<int>(pt->type == gpcjson::Value::Arr ? pt->arr.size() : 0));
    st.bindText(8, gpcjson::dump(pt, 0));
    st.bindText(9, nowIso());
    if (!st.execDone()) return fail(sqlite3_errmsg(g_db));
    return ok("\"id\":" + esc(id) + ",\"t0\":" + gpcjson::numToStr(t0) + ",\"t1\":" + gpcjson::numToStr(t1) +
              ",\"npoints\":" + gpcjson::numToStr(static_cast<double>(pt->type == gpcjson::Value::Arr ? pt->arr.size() : 0)));
}

std::string cmdItemList(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string projectId = req->at("project_id")->asStr();
    const std::string kind = req->at("kind")->asStr();
    std::string sql = "SELECT id,project_id,kind,name,t0,t1,npoints,added_at FROM sequence_items";
    if (!projectId.empty()) sql += " WHERE project_id='" + projectId + "'";
    if (!kind.empty()) sql += (projectId.empty() ? " WHERE" : " AND") + std::string("kind='") + kind + "'";
    sql += " ORDER BY added_at, name";
    Stmt st(sql);
    if (!st.prepare(err)) return fail(err);
    std::string out = "[";
    bool first = true;
    while (st.stepRow()) {
        if (!first) out += ",";
        first = false;
        out += "{\"id\":" + esc(st.colText(0)) + ",\"project_id\":" + esc(st.colText(1)) +
               ",\"kind\":" + esc(st.colText(2)) + ",\"name\":" + esc(st.colText(3)) +
               ",\"t0\":" + gpcjson::numToStr(st.colDouble(4)) + ",\"t1\":" + gpcjson::numToStr(st.colDouble(5)) +
               ",\"npoints\":" + gpcjson::numToStr(st.colInt(6)) + ",\"added_at\":" + esc(st.colText(7)) + "}";
    }
    return ok("\"items\":" + out + "]");
}

std::string cmdItemDel(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    Stmt st("DELETE FROM sequence_items WHERE id=? AND project_id=?");
    if (!st.prepare(err)) return fail(err);
    st.bindText(1, req->at("id")->asStr());
    st.bindText(2, req->at("project_id")->asStr());
    if (!st.execDone()) return fail(sqlite3_errmsg(g_db));
    return ok("\"deleted\":" + gpcjson::numToStr(static_cast<double>(sqlite3_changes(g_db))));
}

std::string cmdMethodSave(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string now = nowIso();
    const gpcjson::ValuePtr& pts = req->at("points");
    const int nStd = pts->type == gpcjson::Value::Arr ? static_cast<int>(pts->arr.size()) : 0;
    const std::string projectId = req->at("project_id")->asStr();
    const std::string name = req->at("name")->asStr("未命名方法");
    const int calType = static_cast<int>(req->at("cal_type")->asNum(1.0));
    const int deg = static_cast<int>(req->at("deg")->asNum(2.0));
    const std::string coef = gpcjson::dump(req->at("coef"), 0);
    const double r = req->at("r")->asNum(0.0);
    const double r2 = req->at("r2")->asNum(0.0);

    // same name in the same project -> update that method instead of adding a copy
    std::string id;
    bool updated = false;
    {
        Stmt find("SELECT id FROM methods WHERE COALESCE(project_id,'')=? AND name=?");
        if (!find.prepare(err)) return fail(err);
        find.bindText(1, projectId);
        find.bindText(2, name);
        if (find.stepRow()) {
            id = find.colText(0);
            updated = true;
        }
    }

    if (updated) {
        Stmt up("UPDATE methods SET cal_type=?,deg=?,coef=?,r=?,r2=?,std_count=?,updated_at=? WHERE id=?");
        if (!up.prepare(err)) return fail(err);
        up.bindInt(1, calType);
        up.bindInt(2, deg);
        up.bindText(3, coef);
        up.bindDouble(4, r);
        up.bindDouble(5, r2);
        up.bindInt(6, nStd);
        up.bindText(7, now);
        up.bindText(8, id);
        if (!up.execDone()) return fail(sqlite3_errmsg(g_db));
        Stmt del("DELETE FROM method_points WHERE method_id=?");
        if (!del.prepare(err)) return fail(err);
        del.bindText(1, id);
        if (!del.execDone()) return fail(sqlite3_errmsg(g_db));
    } else {
        id = newId("mth");
        Stmt st("INSERT INTO methods(id,project_id,name,cal_type,deg,coef,r,r2,std_count,created_at,updated_at)"
                " VALUES(?,?,?,?,?,?,?,?,?,?,?)");
        if (!st.prepare(err)) return fail(err);
        st.bindText(1, id);
        if (projectId.empty()) st.bindNull(2); else st.bindText(2, projectId);
        st.bindText(3, name);
        st.bindInt(4, calType);
        st.bindInt(5, deg);
        st.bindText(6, coef);
        st.bindDouble(7, r);
        st.bindDouble(8, r2);
        st.bindInt(9, nStd);
        st.bindText(10, now);
        st.bindText(11, now);
        if (!st.execDone()) return fail(sqlite3_errmsg(g_db));
    }

    if (nStd > 0) {
        Stmt sp("INSERT INTO method_points(method_id,idx,tr,mw,label) VALUES(?,?,?,?,?)");
        if (!sp.prepare(err)) return fail(err);
        for (int i = 0; i < nStd; ++i) {
            const gpcjson::ValuePtr& p = pts->arr[static_cast<size_t>(i)];
            sp.bindText(1, id);
            sp.bindInt(2, i);
            sp.bindDouble(3, p->arr[0]->asNum(0.0));
            sp.bindDouble(4, p->arr.size() > 1 ? p->arr[1]->asNum(0.0) : 0.0);
            sp.bindText(5, p->arr.size() > 2 ? p->arr[2]->asStr("") : std::string());
            if (!sp.execDone()) return fail(sqlite3_errmsg(g_db));
            sp.reset();
        }
    }
    return ok("\"id\":" + esc(id) + ",\"std_count\":" + gpcjson::numToStr(nStd) + ",\"created_at\":" + esc(now) +
              ",\"updated\":" + (updated ? "true" : "false"));
}

std::string cmdMethodDel(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string id = req->at("id")->asStr();
    const std::string name = req->at("name")->asStr();
    const std::string projectId = req->at("project_id")->asStr();

    // find the method id (by id or by name inside the project)
    std::string target = id;
    if (target.empty() && !name.empty()) {
        Stmt find("SELECT id FROM methods WHERE COALESCE(project_id,'')=? AND name=?");
        if (!find.prepare(err)) return fail(err);
        find.bindText(1, projectId);
        find.bindText(2, name);
        if (find.stepRow()) target = find.colText(0);
    }
    if (target.empty()) return ok("\"deleted\":0");

    {
        Stmt dp("DELETE FROM method_points WHERE method_id=?");
        if (!dp.prepare(err)) return fail(err);
        dp.bindText(1, target);
        if (!dp.execDone()) return fail(sqlite3_errmsg(g_db));
    }
    Stmt st("DELETE FROM methods WHERE id=?");
    if (!st.prepare(err)) return fail(err);
    st.bindText(1, target);
    if (!st.execDone()) return fail(sqlite3_errmsg(g_db));
    return ok("\"deleted\":" + gpcjson::numToStr(static_cast<double>(sqlite3_changes(g_db))) +
              ",\"id\":" + esc(target));
}

std::string methodJson(const std::string& id, const std::string& projectId, const std::string& name,
                       int calType, int deg, const std::string& coef, double r, double r2,
                       int nStd, const std::string& createdAt) {
    std::string out = "{\"id\":" + esc(id) + ",\"project_id\":" + esc(projectId) + ",\"name\":" + esc(name) +
                      ",\"cal_type\":" + gpcjson::numToStr(calType) + ",\"deg\":" + gpcjson::numToStr(deg) +
                      ",\"coef\":" + coef + ",\"r\":" + gpcjson::numToStr(r) + ",\"r2\":" + gpcjson::numToStr(r2) +
                      ",\"std_count\":" + gpcjson::numToStr(nStd) + ",\"created_at\":" + esc(createdAt) + "}";
    return out;
}

std::string cmdMethodList(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string projectId = req->at("project_id")->asStr();
    std::string sql = "SELECT id,project_id,name,cal_type,deg,coef,r,r2,std_count,created_at FROM methods";
    if (!projectId.empty()) sql += " WHERE project_id='" + projectId + "'";
    sql += " ORDER BY updated_at DESC, name";
    Stmt st(sql);
    if (!st.prepare(err)) return fail(err);
    std::string out = "[";
    bool first = true;
    while (st.stepRow()) {
        if (!first) out += ",";
        first = false;
        out += methodJson(st.colText(0), st.colText(1), st.colText(2), st.colInt(3), st.colInt(4),
                          st.colText(5), st.colDouble(6), st.colDouble(7), st.colInt(8), st.colText(9));
    }
    return ok("\"methods\":" + out + "]");
}

std::string cmdMethodGet(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    Stmt st("SELECT id,project_id,name,cal_type,deg,coef,r,r2,std_count,created_at FROM methods WHERE id=?");
    if (!st.prepare(err)) return fail(err);
    st.bindText(1, req->at("id")->asStr());
    if (!st.stepRow()) return fail("method not found");
    std::string points = "[";
    {
        Stmt sp("SELECT idx,tr,mw,label FROM method_points WHERE method_id=? ORDER BY idx");
        if (!sp.prepare(err)) return fail(err);
        sp.bindText(1, st.colText(0));
        bool first = true;
        while (sp.stepRow()) {
            if (!first) points += ",";
            first = false;
            points += "[" + gpcjson::numToStr(sp.colDouble(1)) + "," + gpcjson::numToStr(sp.colDouble(2)) + "," +
                      esc(sp.colText(3)) + "]";
        }
    }
    points += "]";
    // ok() already closes the outer object -> no extra brace here.
    return ok("\"method\":" + methodJson(st.colText(0), st.colText(1), st.colText(2), st.colInt(3), st.colInt(4),
                                           st.colText(5), st.colDouble(6), st.colDouble(7), st.colInt(8), st.colText(9)) +
              ",\"points\":" + points);
}

std::string cmdResultSave(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string id = newId("res");
    Stmt st("INSERT INTO results(id,project_id,method_id,sample_item_id,sample_name,created_at,summary)"
            " VALUES(?,?,?,?,?,?,?)");
    if (!st.prepare(err)) return fail(err);
    st.bindText(1, id);
    st.bindText(2, req->at("project_id")->asStr());
    if (req->at("method_id")->asStr().empty()) st.bindNull(3); else st.bindText(3, req->at("method_id")->asStr());
    if (req->at("sample_item_id")->asStr().empty()) st.bindNull(4); else st.bindText(4, req->at("sample_item_id")->asStr());
    st.bindText(5, req->at("sample_name")->asStr("样品"));
    st.bindText(6, nowIso());
    st.bindText(7, gpcjson::dump(req->at("summary"), 0));
    if (!st.execDone()) return fail(sqlite3_errmsg(g_db));
    const gpcjson::ValuePtr& rows = req->at("rows");
    if (rows->type == gpcjson::Value::Arr) {
        Stmt sr("INSERT INTO result_rows(result_id,kind,idx,data) VALUES(?,?,?,?)");
        if (!sr.prepare(err)) return fail(err);
        int i = 0;
        for (const auto& r : rows->arr) {
            sr.bindText(1, id);
            sr.bindText(2, r->at("kind")->asStr("row"));
            sr.bindInt(3, i++);
            sr.bindText(4, gpcjson::dump(r->at("data"), 0));
            if (!sr.execDone()) return fail(sqlite3_errmsg(g_db));
            sr.reset();
        }
    }
    return ok("\"id\":" + esc(id));
}

std::string cmdResultList(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string projectId = req->at("project_id")->asStr();
    std::string sql = "SELECT id,project_id,method_id,sample_item_id,sample_name,created_at,summary FROM results";
    if (!projectId.empty()) sql += " WHERE project_id='" + projectId + "'";
    sql += " ORDER BY created_at DESC";
    Stmt st(sql);
    if (!st.prepare(err)) return fail(err);
    std::string out = "[";
    bool first = true;
    while (st.stepRow()) {
        if (!first) out += ",";
        first = false;
        out += "{\"id\":" + esc(st.colText(0)) + ",\"project_id\":" + esc(st.colText(1)) +
               ",\"method_id\":" + esc(st.colText(2)) + ",\"sample_item_id\":" + esc(st.colText(3)) +
               ",\"sample_name\":" + esc(st.colText(4)) + ",\"created_at\":" + esc(st.colText(5)) +
               ",\"summary\":" + st.colText(6) + "}";
    }
    return ok("\"results\":" + out + "]");
}

std::string cmdProjectExport(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string projectId = req->at("project_id")->asStr();
    std::string out = "{\"project\":";
    {
        Stmt st("SELECT id,name,created_at,updated_at,meta FROM projects WHERE id=?");
        if (!st.prepare(err)) return fail(err);
        st.bindText(1, projectId);
        if (!st.stepRow()) return fail("project not found");
        out += "{\"id\":" + esc(st.colText(0)) + ",\"name\":" + esc(st.colText(1)) +
               ",\"created_at\":" + esc(st.colText(2)) + ",\"updated_at\":" + esc(st.colText(3)) +
               ",\"meta\":" + st.colText(4) + "}";
    }
    {
        Stmt st("SELECT id,kind,name,t0,t1,npoints,payload,added_at FROM sequence_items WHERE project_id=? ORDER BY added_at");
        if (!st.prepare(err)) return fail(err);
        st.bindText(1, projectId);
        std::string arr = "[";
        bool first = true;
        while (st.stepRow()) {
            if (!first) arr += ",";
            first = false;
            arr += "{\"id\":" + esc(st.colText(0)) + ",\"kind\":" + esc(st.colText(1)) + ",\"name\":" + esc(st.colText(2)) +
                   ",\"t0\":" + gpcjson::numToStr(st.colDouble(3)) + ",\"t1\":" + gpcjson::numToStr(st.colDouble(4)) +
                   ",\"npoints\":" + gpcjson::numToStr(st.colInt(5)) + ",\"added_at\":" + esc(st.colText(7)) +
                   ",\"points\":" + st.colText(6) + "}";
        }
        out += ",\"items\":" + arr + "]";
    }
    {
        Stmt st("SELECT id,project_id,name,cal_type,deg,coef,r,r2,std_count,created_at FROM methods WHERE project_id=? ORDER BY name");
        if (!st.prepare(err)) return fail(err);
        st.bindText(1, projectId);
        std::string arr = "[";
        bool first = true;
        while (st.stepRow()) {
            if (!first) arr += ",";
            first = false;
            arr += methodJson(st.colText(0), st.colText(1), st.colText(2), st.colInt(3), st.colInt(4),
                              st.colText(5), st.colDouble(6), st.colDouble(7), st.colInt(8), st.colText(9));
        }
        out += ",\"methods\":" + arr + "]";
    }
    {
        Stmt st("SELECT id,method_id,sample_name,created_at,summary FROM results WHERE project_id=? ORDER BY created_at");
        if (!st.prepare(err)) return fail(err);
        st.bindText(1, projectId);
        std::string arr = "[";
        bool first = true;
        while (st.stepRow()) {
            if (!first) arr += ",";
            first = false;
            arr += "{\"id\":" + esc(st.colText(0)) + ",\"method_id\":" + esc(st.colText(1)) +
                   ",\"sample_name\":" + esc(st.colText(2)) + ",\"created_at\":" + esc(st.colText(3)) +
                   ",\"summary\":" + st.colText(4) + "}";
        }
        out += ",\"results\":" + arr + "]";
    }
    out += "}";
    // ok() already closes the outer object -> no extra brace here.
    return ok("\"data\":" + out);
}

// Consistent online backup of the whole database file.
// The store runs in WAL mode, so a plain copy of gpc.db would silently lose
// everything still sitting in gpc.db-wal; sqlite3_backup_* copies a snapshot
// that is safe to take while the app keeps writing.
std::string cmdBackup(const gpcjson::ValuePtr& req) {
    std::string err;
    if (!ensureDb(req, err)) return fail(err);
    const std::string to = req->at("to")->asStr();
    if (to.empty()) return fail("missing 'to' (backup target path)");

    sqlite3* dst = nullptr;
    if (sqlite3_open(to.c_str(), &dst) != SQLITE_OK) {
        err = dst ? sqlite3_errmsg(dst) : "cannot open backup target";
        if (dst) sqlite3_close(dst);
        return fail("backup target: " + err);
    }
    sqlite3_backup* bk = sqlite3_backup_init(dst, "main", g_db, "main");
    if (!bk) {
        err = sqlite3_errmsg(dst);
        sqlite3_close(dst);
        return fail("backup init: " + err);
    }
    const int rc = sqlite3_backup_step(bk, -1);  // -1 = copy every page
    const int pages = sqlite3_backup_pagecount(bk);
    sqlite3_backup_finish(bk);
    if (rc != SQLITE_DONE) {
        err = sqlite3_errmsg(dst);
        sqlite3_close(dst);
        return fail("backup step: " + err);
    }
    if (sqlite3_close(dst) != SQLITE_OK) return fail("backup close failed");

    long size = 0;
    if (std::FILE* f = std::fopen(to.c_str(), "rb")) {
        std::fseek(f, 0, SEEK_END);
        size = std::ftell(f);
        std::fclose(f);
    }
    return ok("\"path\":" + esc(to) + ",\"bytes\":" + gpcjson::numToStr((double)size) +
              ",\"pages\":" + gpcjson::numToStr((double)pages));
}

} // namespace

std::string dbApiHandle(const std::string& requestJson) {
    const gpcjson::ValuePtr req = gpcjson::parse(requestJson);
    if (!req || req->type != gpcjson::Value::Obj) return fail("invalid request json");
    const std::string cmd = req->at("cmd")->asStr();
    if (cmd == "db_open") {
        std::string err;
        if (!dbOpen(req->at("path")->asStr(), err)) return fail(err);
        return ok("\"path\":" + esc(req->at("path")->asStr()));
    }
    if (cmd == "db_project_new") return cmdProjectNew(req);
    if (cmd == "db_project_list") return cmdProjectList();
    if (cmd == "db_item_add") return cmdItemAdd(req);
    if (cmd == "db_item_list") return cmdItemList(req);
    if (cmd == "db_item_del") return cmdItemDel(req);
    if (cmd == "db_method_save") return cmdMethodSave(req);
    if (cmd == "db_method_list") return cmdMethodList(req);
    if (cmd == "db_method_get") return cmdMethodGet(req);
    if (cmd == "db_method_del") return cmdMethodDel(req);
    if (cmd == "db_result_save") return cmdResultSave(req);
    if (cmd == "db_result_list") return cmdResultList(req);
    if (cmd == "db_project_export") return cmdProjectExport(req);
    if (cmd == "db_backup") return cmdBackup(req);
    return fail("unknown db command: " + cmd);
}

} // namespace gpcpp
