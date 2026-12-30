#include "views/components/auth/AccountExcelImportTab.h"

#include "core/async/AsyncTaskRunner.h"
#include "modules/auth/AuthRepository.h"
#include "modules/organization/OrganizationRepository.h"
#include "views/components/common/WorkspaceUiUtils.h"
#include "views/dialogs/common/FramelessModalDialog.h"

#include <QDragEnterEvent>
#include <QDropEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMimeData>
#include <QMouseEvent>
#include <QProgressBar>
#include <QPushButton>
#include <QSet>
#include <QStackedWidget>
#include <QTableWidget>
#include <QUrl>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace salaryreport::views::ui_utils;

namespace salaryreport::views::auth {

namespace {
class AccountExcelDropZone final : public QWidget {
public:
    explicit AccountExcelDropZone(const std::function<void()>& onClick,
                                  const std::function<void(const QString&)>& onDropFile, QWidget* parent = nullptr)
        : QWidget(parent), onClick_(onClick), onDropFile_(onDropFile) {
        setAcceptDrops(true);
        setCursor(Qt::PointingHandCursor);
    }

protected:
    void dragEnterEvent(QDragEnterEvent* e) override {
        if (e->mimeData()->hasUrls()) {
            const auto urls = e->mimeData()->urls();
            if (!urls.isEmpty() && isSupported(urls.first().toLocalFile())) {
                e->acceptProposedAction();
                return;
            }
        }
        e->ignore();
    }

    void dropEvent(QDropEvent* e) override {
        const auto urls = e->mimeData()->urls();
        if (!urls.isEmpty()) {
            const QString p = urls.first().toLocalFile();
            if (isSupported(p) && onDropFile_) {
                e->acceptProposedAction();
                onDropFile_(p);
                return;
            }
        }
        e->ignore();
    }

    void mouseReleaseEvent(QMouseEvent* e) override {
        if (e->button() == Qt::LeftButton && onClick_) onClick_();
        QWidget::mouseReleaseEvent(e);
    }

private:
    static bool isSupported(const QString& path) {
        const QString low = path.toLower();
        return low.endsWith(u".xlsx"_s) || low.endsWith(u".xls"_s);
    }

    std::function<void()> onClick_;
    std::function<void(const QString&)> onDropFile_;
};
} // namespace

AccountExcelImportTab::AccountExcelImportTab(const QString& corpId, const QString& branchId, ThemeMode mode,
                                             QWidget* parent)
    : QWidget(parent), corpId_(corpId), branchId_(branchId), mode_(mode) {
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    auto* headerBar = new QWidget(this);
    headerBar->setObjectName(u"PanelHeaderBar"_s);
    headerBar->setAttribute(Qt::WA_StyledBackground, true);
    auto* hRow = new QHBoxLayout(headerBar);
    hRow->setContentsMargins(20, 12, 20, 12);
    hRow->setSpacing(10);
    hRow->addWidget(
        createPanelTitleBlock(u"Import Karyawan dari Excel"_s,
                              u"Upload massal akun karyawan (.xlsx / .xls) — departemen, divisi & jabatan baru dibuat otomatis"_s,
                              headerBar),
        1);

    reuploadBtn_ = new QPushButton(u"Pilih File Lain"_s, headerBar);
    reuploadBtn_->setCursor(Qt::PointingHandCursor);
    reuploadBtn_->setVisible(false);
    connect(reuploadBtn_, &QPushButton::clicked, this, &AccountExcelImportTab::openFilePicker);

    saveBtn_ = new QPushButton(u"Simpan Semua Karyawan"_s, headerBar);
    saveBtn_->setObjectName(u"PrimaryActionBtn"_s);
    saveBtn_->setCursor(Qt::PointingHandCursor);
    saveBtn_->setVisible(false);
    connect(saveBtn_, &QPushButton::clicked, this, &AccountExcelImportTab::onSaveImport);

    hRow->addWidget(reuploadBtn_);
    hRow->addWidget(saveBtn_);
    root->addWidget(headerBar);

    stack_ = new QStackedWidget(this);
    root->addWidget(stack_, 1);

    // Page 0: Dropzone + Progress
    auto* dropPage = new QWidget(stack_);
    auto* dpLay = new QVBoxLayout(dropPage);
    dpLay->setContentsMargins(28, 28, 28, 28);
    dpLay->setSpacing(16);

    dropZone_ = new AccountExcelDropZone(
        [this]() { openFilePicker(); }, [this](const QString& p) { startParsingFile(p); }, dropPage);
    dropZone_->setMinimumHeight(240);
    dropZone_->setStyleSheet(
        u"QWidget { border: 2px dashed rgba(59,130,246,0.55); border-radius: 12px; background: rgba(59,130,246,0.04); }"_s);
    auto* dzCol = new QVBoxLayout(dropZone_);
    dzCol->setAlignment(Qt::AlignCenter);
    dzCol->setSpacing(8);

    dropTitleLbl_ = new QLabel(u"Tarik & lepas file Excel (.xlsx / .xls) ke sini, atau klik untuk memilih"_s, dropZone_);
    dropTitleLbl_->setAlignment(Qt::AlignCenter);
    dropTitleLbl_->setStyleSheet(u"font-size: 14px; font-weight: 700; border: none; background: transparent;"_s);
    dropSubLbl_ = new QLabel(
        u"Kolom: Kode Karyawan, Username, Nama Lengkap, Email Slip, Tanggal Lahir, Departemen, Divisi, Jabatan, Role, Password, Status Aktif"_s,
        dropZone_);
    dropSubLbl_->setAlignment(Qt::AlignCenter);
    dropSubLbl_->setWordWrap(true);
    dropSubLbl_->setStyleSheet(u"font-size: 11.5px; color: #64748B; border: none; background: transparent;"_s);

    dzCol->addWidget(dropTitleLbl_);
    dzCol->addWidget(dropSubLbl_);
    dpLay->addWidget(dropZone_, 1);

    progressBar_ = new QProgressBar(dropPage);
    progressBar_->setRange(0, 0);
    progressBar_->setFixedHeight(8);
    progressBar_->setTextVisible(false);
    progressBar_->setVisible(false);
    dpLay->addWidget(progressBar_);

    statusLbl_ = new QLabel(dropPage);
    statusLbl_->setAlignment(Qt::AlignCenter);
    statusLbl_->setStyleSheet(u"font-size: 12px; color: #64748B;"_s);
    statusLbl_->setVisible(false);
    dpLay->addWidget(statusLbl_);

    stack_->addWidget(dropPage);

    // Page 1: Preview Table
    auto* previewPage = new QWidget(stack_);
    auto* pvLay = new QVBoxLayout(previewPage);
    pvLay->setContentsMargins(0, 0, 0, 0);
    pvLay->setSpacing(0);

    summaryLbl_ = new QLabel(previewPage);
    summaryLbl_->setStyleSheet(u"padding: 10px 20px; font-size: 12px; font-weight: 600;"_s);
    pvLay->addWidget(summaryLbl_);

    previewTable_ = createCleanTable(
        {u"Baris"_s, u"Kode"_s, u"Username"_s, u"Nama Lengkap"_s, u"Email"_s, u"Tgl Lahir"_s, u"Departemen"_s,
         u"Divisi"_s, u"Jabatan"_s, u"Role"_s, u"Status"_s},
        3, previewPage);
    pvLay->addWidget(previewTable_, 1);
    stack_->addWidget(previewPage);
}

void AccountExcelImportTab::openFilePicker() {
    QFileDialog dlg(this, u"Pilih File Excel Karyawan"_s);
    dlg.setFileMode(QFileDialog::ExistingFile);
    dlg.setNameFilters({u"Excel Files (*.xlsx *.xls)"_s, u"All Files (*)"_s});
    if (dlg.exec() != QDialog::Accepted || dlg.selectedFiles().isEmpty()) return;
    startParsingFile(dlg.selectedFiles().first());
}

void AccountExcelImportTab::startParsingFile(const QString& filePath) {
    filePath_ = filePath;
    stack_->setCurrentIndex(0);
    progressBar_->setVisible(true);
    statusLbl_->setVisible(true);
    statusLbl_->setText(u"Membaca & memvalidasi %1..."_s.arg(QFileInfo(filePath).fileName()));
    reuploadBtn_->setVisible(false);
    saveBtn_->setVisible(false);

    core::AsyncTaskRunner::run(
        this,
        [filePath, corpId = corpId_, branchId = branchId_]() -> modules::auth::AccountImportParseResult {
            auto parsed = modules::auth::AccountSpreadsheetImporter::parseExcelFile(filePath);
            if (!parsed.ok) return parsed;

            modules::organization::OrganizationRepository orgRepo;
            QSet<QString> depts, divs, jobs;
            for (const auto& d : orgRepo.listDepartments(corpId, branchId)) {
                depts.insert(d.code.trimmed().toLower());
                depts.insert(d.name.trimmed().toLower());
            }
            for (const auto& d : orgRepo.listDivisions(corpId, branchId)) {
                divs.insert(d.code.trimmed().toLower());
                divs.insert(d.name.trimmed().toLower());
            }
            for (const auto& j : orgRepo.listJobTitles(corpId, branchId)) {
                jobs.insert(j.code.trimmed().toLower());
                jobs.insert(j.name.trimmed().toLower());
            }

            QSet<QString> existingAcc;
            for (const auto& a : modules::auth::AuthRepository().listAccounts(corpId, branchId)) {
                if (!a.employeeCode.isEmpty()) existingAcc.insert(a.employeeCode.trimmed().toLower());
                if (!a.username.isEmpty()) existingAcc.insert(a.username.trimmed().toLower());
            }

            for (auto& r : parsed.rows) {
                r.isUpdate = existingAcc.contains(r.employeeCode.trimmed().toLower()) ||
                             existingAcc.contains(r.username.trimmed().toLower());
                if (!r.departmentName.trimmed().isEmpty()) {
                    const QString k = r.departmentName.trimmed().toLower();
                    if (!depts.contains(k)) {
                        r.willCreateDept = true;
                        depts.insert(k);
                    }
                }
                if (!r.divisionName.trimmed().isEmpty()) {
                    const QString k = r.divisionName.trimmed().toLower();
                    if (!divs.contains(k)) {
                        r.willCreateDiv = true;
                        divs.insert(k);
                    }
                }
                if (!r.jobTitleName.trimmed().isEmpty()) {
                    const QString k = r.jobTitleName.trimmed().toLower();
                    if (!jobs.contains(k)) {
                        r.willCreateJob = true;
                        jobs.insert(k);
                    }
                }
            }
            return parsed;
        },
        [this](const modules::auth::AccountImportParseResult& res) {
            progressBar_->setVisible(false);
            statusLbl_->setVisible(false);
            parseResult_ = res;
            if (!res.ok) {
                FramelessModalDialog::notice(u"Gagal Membaca Excel"_s, res.error, mode_, this);
                return;
            }
            renderPreview();
        });
}

void AccountExcelImportTab::renderPreview() {
    stack_->setCurrentIndex(1);
    reuploadBtn_->setVisible(true);
    saveBtn_->setVisible(true);

    int newDepts = 0, newDivs = 0, newJobs = 0, updates = 0;
    for (const auto& r : parseResult_.rows) {
        if (r.isUpdate) ++updates;
        if (r.willCreateDept) ++newDepts;
        if (r.willCreateDiv) ++newDivs;
        if (r.willCreateJob) ++newJobs;
    }

    summaryLbl_->setText(
        u"File: %1  ·  %2 karyawan (%3 baru, %4 update)  ·  Auto-create: %5 Dept, %6 Divisi, %7 Jabatan"_s
            .arg(QFileInfo(filePath_).fileName())
            .arg(parseResult_.rows.size())
            .arg(parseResult_.rows.size() - updates)
            .arg(updates)
            .arg(newDepts)
            .arg(newDivs)
            .arg(newJobs));

    previewTable_->setRowCount(0);
    for (const auto& r : parseResult_.rows) {
        const int row = previewTable_->rowCount();
        previewTable_->insertRow(row);
        QStringList tags;
        tags << (r.isUpdate ? u"UPDATE"_s : u"BARU"_s);
        if (r.willCreateDept) tags << u"+Dept"_s;
        if (r.willCreateDiv) tags << u"+Divisi"_s;
        if (r.willCreateJob) tags << u"+Jabatan"_s;

        previewTable_->setItem(row, 0, new QTableWidgetItem(QString::number(r.rowNo)));
        previewTable_->setItem(row, 1, new QTableWidgetItem(r.employeeCode));
        previewTable_->setItem(row, 2, new QTableWidgetItem(r.username));
        previewTable_->setItem(row, 3, new QTableWidgetItem(r.fullName));
        previewTable_->setItem(row, 4, new QTableWidgetItem(r.email));
        previewTable_->setItem(row, 5, new QTableWidgetItem(r.birthDate));
        previewTable_->setItem(row, 6, new QTableWidgetItem(r.departmentName));
        previewTable_->setItem(row, 7, new QTableWidgetItem(r.divisionName));
        previewTable_->setItem(row, 8, new QTableWidgetItem(r.jobTitleName));
        previewTable_->setItem(row, 9, new QTableWidgetItem(r.roleName.isEmpty() ? u"EMPLOYEE"_s : r.roleName));
        previewTable_->setItem(row, 10, new QTableWidgetItem(tags.join(u" · "_s)));
    }
    fitTableColumnsToContent(previewTable_);
}

void AccountExcelImportTab::onSaveImport() {
    if (!parseResult_.ok || parseResult_.rows.isEmpty()) return;
    saveBtn_->setEnabled(false);
    reuploadBtn_->setEnabled(false);

    core::AsyncTaskRunner::run(
        this,
        [corpId = corpId_, branchId = branchId_, rows = parseResult_.rows]() {
            return modules::auth::AuthRepository().importAccountsAtomic(corpId, branchId, rows);
        },
        [this](const modules::auth::AccountImportSummary& sum) {
            saveBtn_->setEnabled(true);
            reuploadBtn_->setEnabled(true);
            if (!sum.ok) {
                FramelessModalDialog::notice(u"Gagal Import Karyawan"_s, sum.error, mode_, this);
                return;
            }
            FramelessModalDialog::notice(
                u"Import Karyawan Berhasil"_s,
                u"Berhasil memproses %1 karyawan (%2 baru, %3 diperbarui).\n"
                "Organisasi baru dibuat otomatis: %4 Departemen, %5 Divisi, %6 Jabatan."_s
                    .arg(sum.insertedCount + sum.updatedCount)
                    .arg(sum.insertedCount)
                    .arg(sum.updatedCount)
                    .arg(sum.createdDepartments)
                    .arg(sum.createdDivisions)
                    .arg(sum.createdJobTitles),
                mode_, this);
            emit importCompleted();
            emit closeRequested();
        });
}

} // namespace salaryreport::views::auth
