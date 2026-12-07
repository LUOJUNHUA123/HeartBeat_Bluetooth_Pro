#ifndef HEARTRATEZONES_H
#define HEARTRATEZONES_H

// ============================================================================
//  heartratezones.h  ——  心率区间定义（中文标签 + 配色 + 游玩提示）
//
//  需求：加入每个心率阶段的中文显示效果，如「冷静 - 紧张 - 高压」，
//        配合 FPS / 恐怖游戏游玩时，让玩家直观看到自己的情绪强度。
//
//  分 7 档，阈值按 bpm 升序。第 N 档覆盖 [lower, 下一档 lower)。
// ============================================================================

#include <QString>
#include <QColor>
#include <QVector>

struct HeartZone
{
    int     lower;   // 该档下界（含），bpm
    QString name;    // 中文标签（悬浮窗显示）
    QString tag;     // 英文代号（配置文件/日志用）
    QColor  color;   // 主题色
    QString tip;     // 一句游玩提示
};

// 全局区间表（函数内 static，避免静态初始化顺序问题）
inline const QVector<HeartZone> &heartZones()
{
    static const QVector<HeartZone> zones = {
        {   0, QStringLiteral("深静"), QStringLiteral("DEEP"),
             QColor(0x5B, 0x8D, 0xEF), QStringLiteral("深度放松 / 睡眠边缘") },
        {  50, QStringLiteral("冷静"), QStringLiteral("CALM"),
             QColor(0x38, 0xC6, 0xD9), QStringLiteral("冷静沉着，状态很稳") },
        {  65, QStringLiteral("平静"), QStringLiteral("EASY"),
             QColor(0x3D, 0xDC, 0x84), QStringLiteral("平静舒适，日常状态") },
        {  85, QStringLiteral("专注"), QStringLiteral("FOCUS"),
             QColor(0xF2, 0xD9, 0x4E), QStringLiteral("注意力集中，轻负荷") },
        { 105, QStringLiteral("紧张"), QStringLiteral("TENSE"),
             QColor(0xFF, 0x9F, 0x43), QStringLiteral("紧张兴奋，肾上腺素上来啦") },
        { 125, QStringLiteral("高压"), QStringLiteral("STRESS"),
             QColor(0xFF, 0x5C, 0x5C), QStringLiteral("高压警戒！心跳明显加速") },
        { 150, QStringLiteral("爆表"), QStringLiteral("MAX"),
             QColor(0xC5, 0x6B, 0xFF), QStringLiteral("极限状态，注意别太拼") },
    };
    return zones;
}

// 根据 bpm 返回对应区间（找不到时返回最低档）
inline const HeartZone &zoneForBpm(int bpm)
{
    const QVector<HeartZone> &zones = heartZones();
    const HeartZone *hit = &zones.first();
    for (const HeartZone &z : zones) {
        if (bpm >= z.lower)
            hit = &z;
        else
            break;
    }
    return *hit;
}

// 该区间的下一档下界（用于波形/进度归一化），已达顶则返回一个上限哨兵
inline int zoneUpperBound(const HeartZone &zone)
{
    const QVector<HeartZone> &zones = heartZones();
    for (int i = 0; i < zones.size(); ++i) {
        if (zones.at(i).lower == zone.lower) {
            if (i + 1 < zones.size())
                return zones.at(i + 1).lower;
            return 220; // 顶档上限哨兵
        }
    }
    return 220;
}

#endif // HEARTRATEZONES_H
