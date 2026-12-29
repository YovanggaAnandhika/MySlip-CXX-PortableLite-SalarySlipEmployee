#pragma once

#include <QWidget>

class QComboBox;
class QEvent;
class QIntValidator;
class QLabel;
class QLineEdit;
class QPushButton;

namespace salaryreport::views {

class PaginationBar : public QWidget {
    Q_OBJECT
public:
    explicit PaginationBar(QWidget* parent = nullptr);

    void setTotalItems(int totalItems);
    int currentPage() const { return currentPage_; }
    int pageSize() const { return pageSize_; }
    int offset() const { return (currentPage_ - 1) * pageSize_; }

signals:
    void pageChanged(int page, int pageSize);

protected:
    void changeEvent(QEvent* event) override;

private:
    int totalPages() const;
    void goToPage(int page);
    void updateUi();
    void updateNavigationIcons();

    int totalItems_{0};
    int currentPage_{1};
    int pageSize_{20};

    QLabel* infoLbl_{nullptr};
    QComboBox* sizeCombo_{nullptr};
    QPushButton* firstBtn_{nullptr};
    QPushButton* prevBtn_{nullptr};
    QLineEdit* pageInput_{nullptr};
    QIntValidator* pageValidator_{nullptr};
    QLabel* totalPagesLbl_{nullptr};
    QPushButton* nextBtn_{nullptr};
    QPushButton* lastBtn_{nullptr};
};

} // namespace salaryreport::views
