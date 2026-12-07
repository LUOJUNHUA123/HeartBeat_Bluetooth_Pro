#ifndef SETUPWIZARD_H
#define SETUPWIZARD_H

// ============================================================================
//  setupwizard.h  ——  首次使用向导（分步引导，全中文）
// ============================================================================

#include <QWizard>

class SetupWizard : public QWizard
{
    Q_OBJECT
public:
    explicit SetupWizard(QWidget *parent = nullptr);
};

#endif // SETUPWIZARD_H
