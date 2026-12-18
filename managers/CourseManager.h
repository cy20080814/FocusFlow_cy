#pragma once

#include <QList>
#include <QString>

#include "models/Course.h"

class DataService;

// 业务管理层：课程管理（规划文档 5.1：依赖 Course、DataService）
// 模块一：课程增删改查 + 冲突检测 + courses.json 本地持久化。
class CourseManager
{
public:
    explicit CourseManager(DataService* dataService = nullptr);

    bool add(const Course& course);
    bool update(const Course& course);
    bool remove(const QString& id);
    Course findById(const QString& id) const;
    QList<Course> all() const { return m_courses; }
    QList<Course> coursesOnDay(int dayOfWeek) const;
    // 同星期课程时间区间重叠检测；ignoreId 用于编辑时排除自身
    bool hasConflict(const Course& course, const QString& ignoreId = QString()) const;

    void load();                                      // courses.json → 内存
    void save();                                      // 内存 → courses.json
    DataService* dataService() const { return m_dataService; }

private:
    QList<Course> m_courses;
    DataService*  m_dataService = nullptr;
};
