#include "modules/smtp/SmtpService.h"

#include <QFile>
#include <QRegularExpression>
#include <curl/curl.h>
#include <string>

using namespace Qt::StringLiterals;

namespace salaryreport::modules::smtp {

QString SmtpService::renderTemplate(const QString& tpl, const QHash<QString, QString>& vars) {
    if (tpl.isEmpty()) return {};
    static const QRegularExpression rx(uR"(\{\{\s*([a-zA-Z0-9_]+)\s*\}\})"_s);
    QString out;
    out.reserve(tpl.size() + 32);
    qsizetype lastPos = 0;
    auto it = rx.globalMatch(tpl);
    while (it.hasNext()) {
        const auto m = it.next();
        out.append(tpl.mid(lastPos, m.capturedStart() - lastPos));
        const QString key = m.captured(1).toLower();
        if (vars.contains(key)) {
            out.append(vars.value(key));
        } else {
            out.append(m.captured(0));
        }
        lastPos = m.capturedEnd();
    }
    out.append(tpl.mid(lastPos));
    return out;
}

EmailSendResult SmtpService::sendSlipEmail(const SmtpConfigRecord& cfg, const QString& toEmail, const QString& toName,
                                           const QString& subject, const QString& bodyText,
                                           const QString& attachmentPdfPath, const QString& attachmentFilename) {
    if (cfg.host.trimmed().isEmpty() || cfg.fromEmail.trimmed().isEmpty()) {
        return {false, u"Konfigurasi SMTP belum lengkap (Host / From Email kosong)."_s};
    }
    if (toEmail.trimmed().isEmpty()) {
        return {false, u"Alamat email penerima kosong."_s};
    }

    CURL* curl = curl_easy_init();
    if (!curl) {
        return {false, u"Gagal inisialisasi libcurl."_s};
    }

    const QString scheme = (cfg.encryption == u"SSL_TLS"_s) ? u"smtps"_s : u"smtp"_s;
    const QString url = u"%1://%2:%3"_s.arg(scheme, cfg.host.trimmed()).arg(cfg.port);
    const std::string urlStd = url.toStdString();
    const std::string fromStd = cfg.fromEmail.trimmed().toStdString();
    const std::string toStd = toEmail.trimmed().toStdString();

    curl_easy_setopt(curl, CURLOPT_URL, urlStd.c_str());
    curl_easy_setopt(curl, CURLOPT_MAIL_FROM, fromStd.c_str());
    if (cfg.encryption == u"STARTTLS"_s || cfg.encryption == u"SSL_TLS"_s) {
        curl_easy_setopt(curl, CURLOPT_USE_SSL, static_cast<long>(CURLUSESSL_ALL));
    }
    if (!cfg.username.trimmed().isEmpty()) {
        curl_easy_setopt(curl, CURLOPT_USERNAME, cfg.username.trimmed().toStdString().c_str());
        curl_easy_setopt(curl, CURLOPT_PASSWORD, cfg.passwordPlain.toStdString().c_str());
    }
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 30L);

    struct curl_slist* recipients = nullptr;
    recipients = curl_slist_append(recipients, toStd.c_str());
    curl_easy_setopt(curl, CURLOPT_MAIL_RCPT, recipients);

    const QString fromHeader = cfg.fromName.trimmed().isEmpty()
                                   ? cfg.fromEmail.trimmed()
                                   : u"%1 <%2>"_s.arg(cfg.fromName.trimmed(), cfg.fromEmail.trimmed());
    const QString toHeader = toName.trimmed().isEmpty() ? toEmail.trimmed() : u"%1 <%2>"_s.arg(toName.trimmed(), toEmail.trimmed());

    struct curl_slist* headers = nullptr;
    const std::string hFrom = u"From: %1"_s.arg(fromHeader).toStdString();
    const std::string hTo = u"To: %1"_s.arg(toHeader).toStdString();
    const std::string hSubj = u"Subject: %1"_s.arg(subject).toStdString();
    headers = curl_slist_append(headers, hFrom.c_str());
    headers = curl_slist_append(headers, hTo.c_str());
    headers = curl_slist_append(headers, hSubj.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    curl_mime* mime = curl_mime_init(curl);
    curl_mimepart* textPart = curl_mime_addpart(mime);
    const std::string bodyStd = bodyText.toStdString();
    curl_mime_data(textPart, bodyStd.c_str(), CURL_ZERO_TERMINATED);
    curl_mime_type(textPart, "text/plain; charset=utf-8");

    if (!attachmentPdfPath.isEmpty() && QFile::exists(attachmentPdfPath)) {
        curl_mimepart* filePart = curl_mime_addpart(mime);
        curl_mime_filedata(filePart, attachmentPdfPath.toUtf8().constData());
        curl_mime_type(filePart, "application/pdf");
        curl_mime_encoder(filePart, "base64");
        if (!attachmentFilename.isEmpty()) {
            curl_mime_filename(filePart, attachmentFilename.toUtf8().constData());
        }
    }

    curl_easy_setopt(curl, CURLOPT_MIMEPOST, mime);

    const CURLcode res = curl_easy_perform(curl);
    EmailSendResult out;
    if (res == CURLE_OK) {
        out.ok = true;
    } else {
        out.ok = false;
        out.error = QString::fromUtf8(curl_easy_strerror(res));
    }

    curl_mime_free(mime);
    curl_slist_free_all(headers);
    curl_slist_free_all(recipients);
    curl_easy_cleanup(curl);
    return out;
}

} // namespace salaryreport::modules::smtp
