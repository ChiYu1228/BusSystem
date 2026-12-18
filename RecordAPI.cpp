#include "API.h"

using namespace std;

// 记录编号不会因删除而改变，不能直接把 recordId 当成顺序表下标。
int RecordAPI::findIndex(int recordId) const {
    for (int i = 0; i < db.records.size(); ++i) {
        if (db.records[i].recordId == recordId) return i;
    }
    return -1;
}

int RecordAPI::addRecord(const RunRecord& record) {
    if (!db.validRecord(record)) return 0;
    RunRecord row = record;
    row.recordId = db.nextRecordId++;
    db.records.pushBack(row);
    db.autoSave();
    return row.recordId;
}

const RunRecord* RecordAPI::getRecord(int recordId) const {
    int i = findIndex(recordId);
    return i < 0 ? nullptr : &db.records[i];
}

bool RecordAPI::updateRecord(const RunRecord& record) {
    int i = findIndex(record.recordId);
    if (i < 0 || !db.validRecord(record)) return false;
    db.records[i] = record;
    db.autoSave();
    return true;
}

bool RecordAPI::deleteRecord(int recordId) {
    if (!db.records.erase(findIndex(recordId))) return false;
    db.autoSave();
    return true;
}

vector<RunRecord> RecordAPI::listRecords(int lineId) const {
    vector<RunRecord> result;
    for (int i = 0; i < db.records.size(); ++i) {
        if (lineId == 0 || db.records[i].lineId == lineId)
            result.push_back(db.records[i]);
    }
    return result;
}
