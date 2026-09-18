#include <iostream>
#include <sqlite3.h>
#include <string>

class StudentInfo {
public:
  StudentInfo(const std::string &name, const std::string &gender, int age,
              double score)
      : name(name), gender(gender), age(age), score(score) {}

public:
  std::string name;
  std::string gender;
  int age;
  double score;
};

class StudentDB {
public:
  StudentDB(std::string dbName) : _db(nullptr) {
    int ret = sqlite3_open(dbName.c_str(), &_db);
    if (ret != SQLITE_OK) {
      std::cerr << "open db failed : " << sqlite3_errmsg(_db) << std::endl;
    }
    if (!InitDataBase()) {
      sqlite3_close(_db);
    }
  }
  ~StudentDB() {
    if (_db != nullptr) {
      sqlite3_close(_db);
    }
  }

  bool InsertStudentInfo(const StudentInfo &info) {

    const std::string insertSql = R"(
INSERT INTO student (name, gender, age, score)
VALUES (?, ?, ?, ?);
)";

    // 准备SQL语句
    sqlite3_stmt *stmt = nullptr;
    int ret = sqlite3_prepare_v2(_db, insertSql.c_str(), -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
      std::cerr << "prepare stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      return false;
    }

    // 绑定参数
    sqlite3_bind_text(stmt, 1, info.name.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, info.gender.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 3, info.age);
    sqlite3_bind_double(stmt, 4, info.score);

    // 执行SQL语句
    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
      std::cerr << "insert stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      return false;
    }
    // 释放SQL语句
    sqlite3_finalize(stmt);
    return true;
  }

  bool QueryStudentInfo(const std::string &name) {

    const std::string querySql = R"(
SELECT * FROM student WHERE name = ?;
)";
    // 准备SQL语句
    sqlite3_stmt *stmt = nullptr;
    int ret = sqlite3_prepare_v2(_db, querySql.c_str(), -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
      std::cerr << "prepare stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      sqlite3_finalize(stmt);
      return false;
    }

    // 绑定参数
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);

    // 执行SQL语句
    ret = sqlite3_step(stmt);
    if (ret != SQLITE_ROW) {
      std::cerr << "query stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      return false;
    }

    // 提取结果
    int id = sqlite3_column_int(stmt, 0);
    std::string queryname =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1));
    std::string querygender =
        reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2));
    int age = sqlite3_column_int(stmt, 3);
    double score = sqlite3_column_double(stmt, 4);

    std::cout << "查询到学生信息：" << std::endl;
    std::cout << "id: " << id << " ";
    std::cout << "name: " << queryname << " ";
    std::cout << "gender: " << querygender << " ";
    std::cout << "age: " << age << " ";
    std::cout << "score: " << score << std::endl;

    // 释放SQL语句
    sqlite3_finalize(stmt);
    return true;
  }

  bool QueryAllStudentInfo() {
    std::string querySql = R"(
SELECT * FROM student;
)";

    // 准备SQL语句
    sqlite3_stmt *stmt = nullptr;
    auto ret = sqlite3_prepare_v2(_db, querySql.c_str(), -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
      std::cerr << "prepare stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      return false;
    }

    // 执行SQL语句
    ret = sqlite3_step(stmt);
    if (ret != SQLITE_ROW && ret != SQLITE_DONE) {
      std::cerr << "query stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      sqlite3_finalize(stmt);
      return false;
    }

    // 提取结果
    std::cout << "--------------所有学生信息---------------" << std::endl;
    while (ret == SQLITE_ROW) {
      std::cout << "查询到学生信息：" << std::endl;
      int id = sqlite3_column_int(stmt, 0);
      std::cout << "id: " << id << " ";
      std::cout << "name: "
                << reinterpret_cast<const char *>(sqlite3_column_text(stmt, 1))
                << " ";
      std::cout << "gender: "
                << reinterpret_cast<const char *>(sqlite3_column_text(stmt, 2))
                << " ";
      std::cout << "age: " << sqlite3_column_int(stmt, 3) << " ";
      std::cout << "score: " << sqlite3_column_double(stmt, 4) << std::endl;

      // 继续查询下一行
      ret = sqlite3_step(stmt);
    }

    // 检查是否有更多行
    if (ret != SQLITE_DONE) {
      std::cerr << "query stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      sqlite3_finalize(stmt);
      return false;
    }
    // 释放SQL语句
    sqlite3_finalize(stmt);
    return true;
  }

  bool UpdateStudentInfo(const std::string &name, const StudentInfo &info) {
    const std::string updateSql = R"(
UPDATE student SET gender = ?, age = ?, score = ? WHERE name = ?;
)";

    // 准备SQL语句
    sqlite3_stmt *stmt = nullptr;
    int ret = sqlite3_prepare_v2(_db, updateSql.c_str(), -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
      std::cerr << "prepare stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      return false;
    }
    // 绑定参数
    sqlite3_bind_text(stmt, 1, info.gender.c_str(), -1, SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, info.age);
    sqlite3_bind_double(stmt, 3, info.score);
    sqlite3_bind_text(stmt, 4, name.c_str(), -1, SQLITE_TRANSIENT);

    // 执行SQL语句
    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
      std::cerr << "update stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      sqlite3_finalize(stmt);
      return false;
    }
    // 释放SQL语句
    sqlite3_finalize(stmt);
    return true;
  }

  bool DeleteStudentInfo(const std::string &name) {
    std::string deleteSql = R"(
DELETE FROM student WHERE name = ?;
)";
    // 准备SQL语句
    sqlite3_stmt *stmt = nullptr;
    int ret = sqlite3_prepare_v2(_db, deleteSql.c_str(), -1, &stmt, nullptr);
    if (ret != SQLITE_OK) {
      std::cerr << "prepare stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      sqlite3_finalize(stmt);
      return false;
    }
    // 绑定参数
    sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);

    // 执行SQL语句
    ret = sqlite3_step(stmt);
    if (ret != SQLITE_DONE) {
      std::cerr << "delete stmt failed : " << sqlite3_errmsg(_db) << std::endl;
      sqlite3_finalize(stmt);
      return false;
    }
    // 释放SQL语句
    sqlite3_finalize(stmt);
    return true;
  }

private:
  bool InitDataBase() {
    const std::string createTableSql = R"(
CREATE TABLE IF NOT EXISTS student (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    name TEXT,
    gender TEXT,
    age INTEGER,
    score REAL
);
)";
    int ret =
        sqlite3_exec(_db, createTableSql.c_str(), nullptr, nullptr, nullptr);
    if (ret != SQLITE_OK) {
      std::cerr << "create table failed : " << sqlite3_errmsg(_db) << std::endl;
      return false;
    }
    return true;
  }

private:
  sqlite3 *_db;
};

int main() {

  StudentInfo info1("张三", "男", 18, 90.0);
  StudentInfo info2("李四", "女", 19, 85.0);
  StudentInfo info3("王五", "男", 20, 95.0);
  StudentInfo info4("赵六", "女", 21, 88.0);

  StudentDB db("Student.db");
  db.InsertStudentInfo(info1);
  db.InsertStudentInfo(info2);
  db.InsertStudentInfo(info3);
  db.InsertStudentInfo(info4);

  db.QueryAllStudentInfo();

  info2.gender = "男";
  info2.age = 19;
  info2.score = 92.0;
  db.UpdateStudentInfo(info2.name, info2);
  db.QueryStudentInfo(info2.name);

  db.DeleteStudentInfo(info1.name);
  db.QueryAllStudentInfo();

  return 0;
}