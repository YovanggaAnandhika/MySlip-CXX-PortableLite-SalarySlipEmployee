#include "core/sync/FirestoreAuthClient.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QUrl>
#include <curl/curl.h>
#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <vector>

using namespace Qt::StringLiterals;

namespace salaryreport::core::sync {

namespace {

size_t curlWriteCallback(void* contents, size_t size, size_t nmemb, void* userp) {
    const size_t total = size * nmemb;
    static_cast<QByteArray*>(userp)->append(static_cast<const char*>(contents), static_cast<qsizetype>(total));
    return total;
}

QByteArray base64UrlEncode(const QByteArray& raw) {
    return raw.toBase64(QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals);
}

HttpResponse performCurlRequest(const QString& url, const QByteArray& body, const char* contentType,
                                const QString& bearerToken, bool isPost) {
    HttpResponse resp;
    CURL* curl = curl_easy_init();
    if (!curl) {
        resp.error = u"Gagal inisialisasi libcurl."_s;
        return resp;
    }

    struct curl_slist* headers = nullptr;
    if (contentType) {
        headers = curl_slist_append(headers, contentType);
    }
    QByteArray authHeader;
    if (!bearerToken.isEmpty()) {
        authHeader = ("Authorization: Bearer " + bearerToken).toUtf8();
        headers = curl_slist_append(headers, authHeader.constData());
    }

    const QByteArray urlUtf8 = url.toUtf8();
    curl_easy_setopt(curl, CURLOPT_URL, urlUtf8.constData());
    if (headers) curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    if (isPost) {
        curl_easy_setopt(curl, CURLOPT_POST, 1L);
        curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.constData());
        curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(body.size()));
    }
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, curlWriteCallback);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &resp.body);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);

    const CURLcode rc = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.statusCode);
    if (rc != CURLE_OK) {
        resp.error = QString::fromUtf8(curl_easy_strerror(rc));
    }
    resp.txBytes = static_cast<quint64>(body.size());
    resp.rxBytes = static_cast<quint64>(resp.body.size());

    if (headers) curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return resp;
}

} // namespace

HttpResponse CurlFirestoreTransport::postJson(const QString& url, const QByteArray& jsonBody,
                                              const QString& bearerToken) {
    return performCurlRequest(url, jsonBody, "Content-Type: application/json; charset=utf-8", bearerToken, true);
}

HttpResponse CurlFirestoreTransport::postForm(const QString& url, const QByteArray& formBody) {
    return performCurlRequest(url, formBody, "Content-Type: application/x-www-form-urlencoded", QString(), true);
}

HttpResponse CurlFirestoreTransport::getJson(const QString& url, const QString& bearerToken) {
    return performCurlRequest(url, {}, nullptr, bearerToken, false);
}

namespace {
struct StreamCtx {
    const std::function<bool(const QByteArray&)>* onChunk{nullptr};
    const std::atomic<bool>* keepAlive{nullptr};
    quint64 rxBytes{0};
    QByteArray errorBody;
};

size_t streamWriteCb(void* contents, size_t size, size_t nmemb, void* userp) {
    const size_t total = size * nmemb;
    auto* ctx = static_cast<StreamCtx*>(userp);
    ctx->rxBytes += static_cast<quint64>(total);
    if (ctx->keepAlive && !ctx->keepAlive->load(std::memory_order_acquire)) return 0;
    const QByteArray chunk(static_cast<const char*>(contents), static_cast<qsizetype>(total));
    if (ctx->errorBody.size() < 4096) ctx->errorBody.append(chunk.left(4096 - ctx->errorBody.size()));
    if (ctx->onChunk && !(*ctx->onChunk)(chunk)) return 0;
    return total;
}

int streamProgressCb(void* clientp, curl_off_t, curl_off_t, curl_off_t, curl_off_t) {
    const auto* keepAlive = static_cast<const std::atomic<bool>*>(clientp);
    return (keepAlive && !keepAlive->load(std::memory_order_acquire)) ? 1 : 0;
}
} // namespace

HttpResponse CurlFirestoreTransport::streamPostJson(const QString& url, const QByteArray& jsonBody,
                                                    const QString& bearerToken,
                                                    const std::function<bool(const QByteArray& chunk)>& onChunk,
                                                    const std::atomic<bool>& keepAlive) {
    HttpResponse resp;
    CURL* curl = curl_easy_init();
    if (!curl) {
        resp.error = u"Gagal inisialisasi libcurl."_s;
        return resp;
    }

    struct curl_slist* headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/json; charset=utf-8");
    QByteArray authHeader;
    if (!bearerToken.isEmpty()) {
        authHeader = ("Authorization: Bearer " + bearerToken).toUtf8();
        headers = curl_slist_append(headers, authHeader.constData());
    }

    StreamCtx ctx{&onChunk, &keepAlive, 0, {}};
    const QByteArray urlUtf8 = url.toUtf8();
    curl_easy_setopt(curl, CURLOPT_URL, urlUtf8.constData());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, jsonBody.constData());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(jsonBody.size()));
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, streamWriteCb);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
    curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, streamProgressCb);
    curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &keepAlive);
    curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 8L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, 90L);
    curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, 1L);

    const CURLcode rc = curl_easy_perform(curl);
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &resp.statusCode);
    if (rc != CURLE_OK && keepAlive.load(std::memory_order_acquire)) {
        resp.error = QString::fromUtf8(curl_easy_strerror(rc));
    }
    resp.body = ctx.errorBody;
    resp.txBytes = static_cast<quint64>(jsonBody.size());
    resp.rxBytes = ctx.rxBytes;

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);
    return resp;
}

QString FirestoreAuthClient::signJwtRs256(const FirestoreServiceAccount& sa, qint64 nowEpochSecs, QString* errOut) {
    if (!sa.isConfigured()) {
        if (errOut) *errOut = u"Konfigurasi Service Account Firestore belum diisi."_s;
        return {};
    }

    const qint64 iat = (nowEpochSecs > 0) ? nowEpochSecs : QDateTime::currentSecsSinceEpoch();
    const qint64 exp = iat + 3600;

    const QByteArray headerJson = QJsonDocument(QJsonObject{
                                                    {u"alg"_s, u"RS256"_s},
                                                    {u"typ"_s, u"JWT"_s},
                                                })
                                      .toJson(QJsonDocument::Compact);

    const QByteArray claimJson = QJsonDocument(QJsonObject{
                                                   {u"iss"_s, sa.clientEmail},
                                                   {u"scope"_s, u"https://www.googleapis.com/auth/datastore"_s},
                                                   {u"aud"_s, sa.tokenUri},
                                                   {u"iat"_s, iat},
                                                   {u"exp"_s, exp},
                                               })
                                     .toJson(QJsonDocument::Compact);

    const QByteArray signingInput = base64UrlEncode(headerJson) + '.' + base64UrlEncode(claimJson);

    const QByteArray pemBytes = sa.privateKeyPem.toUtf8();
    BIO* bio = BIO_new_mem_buf(pemBytes.constData(), static_cast<int>(pemBytes.size()));
    if (!bio) {
        if (errOut) *errOut = u"Gagal alokasi BIO OpenSSL."_s;
        return {};
    }
    EVP_PKEY* pkey = PEM_read_bio_PrivateKey(bio, nullptr, nullptr, nullptr);
    BIO_free(bio);
    if (!pkey) {
        if (errOut) *errOut = u"Private key PEM Firestore tidak valid."_s;
        return {};
    }

    EVP_MD_CTX* ctx = EVP_MD_CTX_new();
    if (!ctx) {
        EVP_PKEY_free(pkey);
        if (errOut) *errOut = u"Gagal membuat EVP_MD_CTX."_s;
        return {};
    }

    size_t sigLen = 0;
    bool ok = EVP_DigestSignInit(ctx, nullptr, EVP_sha256(), nullptr, pkey) == 1 &&
              EVP_DigestSignUpdate(ctx, signingInput.constData(), static_cast<size_t>(signingInput.size())) == 1 &&
              EVP_DigestSignFinal(ctx, nullptr, &sigLen) == 1;

    std::vector<unsigned char> sigBuf(sigLen);
    if (ok) {
        ok = EVP_DigestSignFinal(ctx, sigBuf.data(), &sigLen) == 1;
    }

    EVP_MD_CTX_free(ctx);
    EVP_PKEY_free(pkey);

    if (!ok) {
        if (errOut) *errOut = u"Gagal menandatangani JWT RS256."_s;
        return {};
    }

    const QByteArray sigRaw(reinterpret_cast<const char*>(sigBuf.data()), static_cast<qsizetype>(sigLen));
    return QString::fromLatin1(signingInput + '.' + base64UrlEncode(sigRaw));
}

QString FirestoreAuthClient::getAccessToken(const FirestoreServiceAccount& sa, IFirestoreTransport& transport,
                                            QString* errOut) {
    QMutexLocker lock(&mutex_);
    const qint64 now = QDateTime::currentSecsSinceEpoch();
    if (!cachedToken_.isEmpty() && now + 120 < expiresAtEpoch_) {
        return cachedToken_;
    }

    const QString jwt = signJwtRs256(sa, now, errOut);
    if (jwt.isEmpty()) return {};

    const QByteArray form = "grant_type=urn%3Aietf%3Aparams%3Aoauth%3Agrant-type%3Ajwt-bearer&assertion=" +
                            QUrl::toPercentEncoding(jwt);
    const HttpResponse resp = transport.postForm(sa.tokenUri, form);
    if (!resp.error.isEmpty() || resp.statusCode < 200 || resp.statusCode >= 300) {
        if (errOut) {
            *errOut = !resp.error.isEmpty()
                          ? resp.error
                          : u"OAuth2 HTTP %1: %2"_s.arg(resp.statusCode).arg(QString::fromUtf8(resp.body));
        }
        return {};
    }

    const auto doc = QJsonDocument::fromJson(resp.body);
    const QString token = doc.object().value(u"access_token"_s).toString();
    const qint64 expiresIn = doc.object().value(u"expires_in"_s).toInteger(3600);
    if (token.isEmpty()) {
        if (errOut) *errOut = u"Response OAuth2 tidak berisi access_token."_s;
        return {};
    }

    cachedToken_ = token;
    expiresAtEpoch_ = now + expiresIn;
    return cachedToken_;
}

void FirestoreAuthClient::invalidateToken() {
    QMutexLocker lock(&mutex_);
    cachedToken_.clear();
    expiresAtEpoch_ = 0;
}

} // namespace salaryreport::core::sync
