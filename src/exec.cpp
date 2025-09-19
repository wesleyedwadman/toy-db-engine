#include "exec.h"
#include "sql_parse.h"
#include "sql_ast.h"
#include "heap.h"
#include "bpt.h"
#include <iostream>
#include <sstream>
#include <unordered_map>
#include <memory>
#include <filesystem>

using std::string;


namespace {

// ---------------- file-local helpers ----------------

static std::string catKey(const std::string& t){ return "cat:tables:"+t; }
static std::string seqKey(const std::string& t){ return "cat:seq:"+t; }
static std::string rowsKey(const std::string& t){ return "tbl:"+t+":rows"; }
static std::string rowKey (const std::string& t, const std::string& id){ return "tbl:"+t+":row:"+id; }

static std::string heapPath(const std::string& table){
    std::filesystem::create_directories("heap");
    return std::string("heap/") + table + ".heap";
}

static std::string encodeRID(const RID& r){
    return std::to_string(r.page_no) + ":" + std::to_string(r.slot_no);
}
static bool decodeRID(const std::string& s, RID& r){
    auto p = s.find(':'); if (p==std::string::npos) return false;
    r.page_no = static_cast<std::uint32_t>(std::stoul(s.substr(0,p)));
    r.slot_no = static_cast<std::uint16_t>(std::stoul(s.substr(p+1)));
    return true;
}

// VERY tiny catalog JSON parser: {"cols":[["id","INT"],["name","TEXT"]]}
struct Catalog {
    std::vector<std::pair<std::string,std::string>> columns; // (name, type)
};

static bool parseCatalog(const std::string& j, Catalog& c) {
    c.columns.clear();
    for (size_t i=0;i<j.size();++i){
        if (j[i]=='"'){
            size_t j1=j.find('"',i+1); if (j1==std::string::npos) break;
            std::string name = j.substr(i+1,j1-i-1);
            size_t q1 = j.find('"', j1+1); if (q1==std::string::npos) break;
            size_t q2 = j.find('"', q1+1); if (q2==std::string::npos) break;
            std::string type = j.substr(q1+1,q2-q1-1);
            c.columns.push_back({name,type});
            i=q2;
        }
    }
    return !c.columns.empty();
}

static std::string json_escape(const std::string& s){
    std::string o; o.reserve(s.size()+2);
    for(char c: s){ if(c=='"'||c=='\\'){ o.push_back('\\'); o.push_back(c);} else o.push_back(c); }
    return o;
}

static std::vector<std::string> extractJsonArrayStrings(const std::string& arr){
    // expects ["1","Alice"] — naive but ok for this demo
    std::vector<std::string> out;
    for(size_t i=0;i<arr.size();++i){
        if(arr[i]=='"'){
            size_t j=arr.find('"', i+1); if(j==std::string::npos) break;
            out.push_back(arr.substr(i+1, j-i-1));
            i=j;
        }
    }
    return out;
}

// in-memory B+tree per table (index on the first column)
static std::unordered_map<std::string, std::unique_ptr<BPlusTree>> g_index_by_table;

static BPlusTree* getIndex(const std::string& table) {
    auto it = g_index_by_table.find(table);
    if (it != g_index_by_table.end()) return it->second.get();
    auto ptr = std::make_unique<BPlusTree>(64);
    auto raw = ptr.get();
    g_index_by_table.emplace(table, std::move(ptr));
    return raw;
}

}

namespace tSQL {

static bool createTable(Storage& db, const StmtCreateTable& S){
    std::string dummy;
    if (db.get(catKey(S.name), dummy)) { std::cout<<"ERROR: table exists\n"; return true; }

    // write catalog
    std::ostringstream js;
    js << "{\"cols\":[";
    for (size_t i=0;i<S.columns.size();++i){
        const auto& cd = S.columns[i];
        js << "[\"" << json_escape(cd.name) << "\",\"" << (cd.type==ColumnType::INT? "INT":"TEXT") << "\"]";
        if (i+1<S.columns.size()) js << ",";
    }
    js << "]}";
    db.set(catKey(S.name), js.str());
    db.set(seqKey(S.name), "1");
    db.set(rowsKey(S.name), "");

    // ensure heap file exists
    HeapFile hf(heapPath(S.name));

    // create an empty in-memory index (first column)
    getIndex(S.name);

    std::cout<<"OK\n";
    return true;
}

static bool insertRow(Storage& db, const tSQL::StmtInsert& S){
    std::string catJson;
    if(!db.get(catKey(S.table), catJson)){std::cout<<"ERROR: bad catalog\n"; return true;}
    Catalog cat;
    if(!parseCatalog(catJson,cat)){std::cout<<"ERROR: bad catalog\n"; return true;}
    if(S.values.size()!=cat.columns.size()){std::cout<<"ERROR: value count mismatch\n"; return true;}

    std::string next; if(!db.get(seqKey(S.table), next)) {std::cout<<"ERROR: seq\n"; return true;}
    long id = std::stol(next);

    std::ostringstream row;
    row << "[";
    for(size_t i=0;i<S.values.size();++i){
        const auto& t = cat.columns[i].second;
        const auto& v = S.values[i];

        if(t=="INT") row << "\"" << v << "\"";
        else row << "\"" << json_escape(v) << "\"";
        if(i+1<S.values.size()) row << ",";
    }

    row << "]";

    std::string idstr = std::to_string(id);
    db.set(rowKey(S.table,idstr), row.str());

    std::string rows;
    db.get(rowsKey(S.table), rows);
    if(!rows.empty() && rows.back()!=',') rows.push_back(',');
    rows += idstr;
    db.set(rowsKey(S.table), rows);

    db.set(seqKey(S.table), std::to_string(id+1));

    std::cout<<"OK\n";
    return true;
}

static bool selectRows(Storage& db, const tSQL::StmtSelect& S){
    std::string catJson;
    if(!db.get(catKey(S.table), catJson)){std::cout<<"ERROR: no such table\n";}
    Catalog cat; if(!parseCatalog(catJson,cat)){std::cout<<"ERROR: bad catalog\n"; return true;}

    std::vector<int> columnIdx;
    if(S.columns.empty()){
        columnIdx.resize(cat.columns.size());
        for(size_t i=0;i<cat.columns.size();++i) columnIdx[i]=(int)i;
    } else {
        for(const auto& name:S.columns){
            bool found = false;
            for(size_t i=0;i<cat.columns.size();++i) if(cat.columns[i].first==name){columnIdx.push_back((int)i); found=true; break;}
            if(!found){std::cout<<"ERROR: unknown column "<<name<<"\n"; return true;}
        }
    }

    std::string rows; db.get(rowsKey(S.table), rows);
    std::istringstream iss(rows);
    std::string id;
    while(std::getline(iss,id,',')){
        if(id.empty()) continue;
        std::string rj; if(!db.get(rowKey(S.table,id), rj)) continue;

        std::vector<std::string> values;
        for(size_t i=0; i<rj.size();++i){
            if(rj[i]=='"'){
                size_t j=rj.find('"',i+1); if(j==std::string::npos) break;
                values.push_back(rj.substr(i+1,j-i-1));
                i=j;
            }
        }

        if(values.size()!=cat.columns.size()) continue;

        if(S.has_where){
            int widx=-1;
            for(size_t i=0;i<cat.columns.size();++i) if(cat.columns[i].first==S.where_column){widx=(int)i; break;}
            if(widx<0){std::cout<<"ERROR: unknown WHERE column\n"; return true;}
            const std::string& lhs = values[(size_t)widx];
            if(lhs != S.where_value) continue;
        }

        bool first = true;
        for(int k: columnIdx) {
            if(!first) std::cout << " ";
            std::cout <<values[(size_t)k];
            first = false;
        }

        std::cout << "\n";
    }

    return true;
}

bool execute(Storage& db, const std::string& sqltxt){
  auto pr = parse(sqltxt);
  if(!pr.ok){ std::cout<<"ERROR: "<<pr.err<<"\n"; return false; }

  if(std::holds_alternative<StmtCreateTable>(pr.stmt))
    return createTable(db, std::get<StmtCreateTable>(pr.stmt));
  if(std::holds_alternative<StmtInsert>(pr.stmt))
    return insertRow(db, std::get<StmtInsert>(pr.stmt));
  if(std::holds_alternative<StmtSelect>(pr.stmt))
    return selectRows(db, std::get<StmtSelect>(pr.stmt));

  std::cout<<"ERROR: unsupported statement\n";
  return false;
}
}



