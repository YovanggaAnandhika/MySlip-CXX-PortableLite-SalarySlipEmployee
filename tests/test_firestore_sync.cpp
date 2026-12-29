#include "core/sync/FirestoreAuthClient.h"
#include "core/sync/FirestoreConfig.h"
#include "core/sync/FirestoreSyncEngine.h"
#include "database/DatabaseManager.h"
#include "database/LocalDbConfig.h"
#include "database/MigrationRunner.h"
#include "database/seeders/SeederRunner.h"
#include "modules/auth/AuthService.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTemporaryDir>
#include <QtTest>
#include <openssl/bio.h>
#include <openssl/evp.h>
#include <openssl/pem.h>

using namespace Qt::StringLiterals;
using namespace salaryreport;

namespace {

QString generateTestRsaPrivateKeyPem() {
    EVP_PKEY* pkey = EVP_RSA_gen(2048);
    if (!pkey) return {};
    BIO* bio = BIO_new(BIO_s_mem());
    PEM_write_bio_PrivateKey(bio, pkey, nullptr, nullptr, 0, nullptr, nullptr);
    BUF_MEM* bptr = nullptr;
    BIO_get_mem_ptr(bio, &bptr);
    const QString pem = QString::fromUtf8(bptr->data, static_cast<int>(bptr->length));
    BIO_free(bio);
    EVP_PKEY_free(pkey);
    return pem;
}

class MockFirestoreTransport final : public core::sync::IFirestoreTransport {
public:
    bool online{false};
    int commitCalls{0};
    QVector<QJsonObject> committedPayloads;
    QHash<QString, core::sync::HttpResponse> getRoutes;

    core::sync::HttpResponse postForm(const QString&, const QByteArray&) override {
        if (!online) return {0, {}, u"Network offline"_s, 0, 0};
        return {200, R"({"access_token":"mock-access-token","expires_in":3600})", {}, 64, 48};
    }

    core::sync::HttpResponse getJson(const QString& url, const QString& bearerToken) override {
        if (!online) return {0, {}, u"Network offline"_s, 0, 0};
        if (bearerToken != u"mock-access-token"_s) return {401, R"({"error":"unauthorized"})", {}, 0, 24};
        int bestLen = -1;
        core::sync::HttpResponse bestResp{404, {}, {}, 0, 0};
        for (auto it = getRoutes.constBegin(); it != getRoutes.constEnd(); ++it) {
            if (url.startsWith(it.key()) && it.key().size() > bestLen) {
                bestLen = it.key().size();
                bestResp = it.value();
            }
        }
        return bestResp;
    }

    core::sync::HttpResponse streamPostJson(const QString&, const QByteArray&, const QString&,
                                            const std::function<bool(const QByteArray&)>&,
                                            const std::atomic<bool>&) override {
        return {200, {}, {}, 0, 0};
    }

    core::sync::HttpResponse postJson(const QString&, const QByteArray& jsonBody, const QString& bearerToken) override {
        if (!online) return {0, {}, u"Network offline"_s, static_cast<quint64>(jsonBody.size()), 0};
        if (bearerToken != u"mock-access-token"_s) return {401, R"({"error":"unauthorized"})", {}, 0, 24};
        ++commitCalls;
        committedPayloads.append(QJsonDocument::fromJson(jsonBody).object());
        return {200, R"({"writeResults":[]})", {}, static_cast<quint64>(jsonBody.size()), 18};
    }
};

} // namespace

class FirestoreSyncTest final : public QObject {
    Q_OBJECT

private slots:
    void testUniqueDefaultDbPathAndSyncId() {
        Q_INIT_RESOURCE(salaryreport);
        if (QFile::exists(QStringLiteral(":/config/firestore_sa.json"))) {
            QVERIFY(core::sync::FirestoreConfig::loadEmbedded().isConfigured());
        }
        const QString p1 = database::LocalDbConfig::defaultDbPath();
        const QString p2 = database::LocalDbConfig::defaultDbPath();
        QVERIFY(p1.contains(u"myslip-"_s));
        QVERIFY(p1.endsWith(u".db"_s));
        QVERIFY(p1 != p2);

        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"sync_id.db"_s), u"SyncPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);

        auto& engine = core::sync::FirestoreSyncEngine::instance();
        const QString id1 = engine.ensureDbSyncId();
        const QString id2 = engine.ensureDbSyncId();
        QVERIFY(id1.startsWith(u"myslip-"_s));
        QCOMPARE(id1, id2);
        db.close();
    }

    void testJwtRs256AndFirestorePayloadConversion() {
        core::sync::FirestoreServiceAccount sa;
        sa.projectId = u"hndgs-test"_s;
        sa.clientEmail = u"sync@hndgs-test.iam.gserviceaccount.com"_s;
        sa.privateKeyPem = generateTestRsaPrivateKeyPem();
        QVERIFY(sa.isConfigured());

        QString err;
        const QString jwt = core::sync::FirestoreAuthClient::signJwtRs256(sa, 1700000000, &err);
        QVERIFY2(!jwt.isEmpty(), qPrintable(err));
        QCOMPARE(jwt.split(QLatin1Char('.')).size(), 3);

        const QJsonObject fields = core::sync::FirestoreSyncEngine::toFirestoreFields(QJsonObject{
            {u"name"_s, u"Budi"_s},
            {u"age"_s, 30},
            {u"active"_s, true},
            {u"note"_s, QJsonValue::Null},
        });
        QCOMPARE(fields.value(u"name"_s).toObject().value(u"stringValue"_s).toString(), u"Budi"_s);
        QCOMPARE(fields.value(u"age"_s).toObject().value(u"integerValue"_s).toString(), u"30"_s);
        QCOMPARE(fields.value(u"active"_s).toObject().value(u"booleanValue"_s).toBool(), true);
        QVERIFY(fields.value(u"note"_s).toObject().contains(u"nullValue"_s));
    }

    void testTransactionalOutboxRollbackAndOfflineToOnlineFlush() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"outbox_e2e.db"_s), u"SyncPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);

        core::sync::FirestoreServiceAccount sa;
        sa.projectId = u"hndgs-test"_s;
        sa.clientEmail = u"sync@hndgs-test.iam.gserviceaccount.com"_s;
        sa.privateKeyPem = generateTestRsaPrivateKeyPem();

        auto mockUnique = std::make_unique<MockFirestoreTransport>();
        auto* mock = mockUnique.get();

        auto& engine = core::sync::FirestoreSyncEngine::instance();
        engine.setServiceAccountForTesting(sa);
        engine.setTransportForTesting(std::move(mockUnique));
        QVERIFY(!engine.ensureDbSyncId().isEmpty());

        // 1. Rolled-back transaction must NOT leave anything in sync_outbox
        const int beforeRollback = engine.pendingCount();
        const auto rbRes = db.transaction([&]() -> database::DbResult {
            auto r = db.execPrepared(u"INSERT INTO corporations(id, code, name) VALUES('corp-rb', 'RB', 'Rollback Corp');"_s, {});
            if (!r.ok) return r;
            return {false, u"forced rollback"_s};
        });
        QVERIFY(!rbRes.ok);
        QCOMPARE(engine.pendingCount(), beforeRollback);

        // 2. Commit INSERT, UPDATE, and DELETE while offline
        QVERIFY(db.execPrepared(u"INSERT INTO corporations(id, code, name) VALUES('corp-1', 'C1', 'Corp One');"_s, {}).ok);
        QVERIFY(db.execPrepared(u"UPDATE corporations SET name='Corp One Updated' WHERE id='corp-1';"_s, {}).ok);
        QVERIFY(db.execPrepared(u"DELETE FROM corporations WHERE id='corp-1';"_s, {}).ok);

        const int pendingOffline = engine.pendingCount();
        QVERIFY(pendingOffline >= 3);

        // Attempt flush while offline: must stay PENDING
        mock->online = false;
        QVERIFY(!engine.flushOnce());
        QCOMPARE(engine.pendingCount(), pendingOffline);
        QCOMPARE(mock->commitCalls, 0);

        // 3. Network comes back online: flush must send all pending items and mark SYNCED
        mock->online = true;
        QVERIFY(engine.flushOnce());
        QCOMPARE(engine.pendingCount(), 0);
        QCOMPARE(mock->commitCalls, 1);
        const QJsonArray writes = mock->committedPayloads.first().value(u"writes"_s).toArray();
        // 1 metadata doc + 1 deduplicated write for corp-1 (latest op = DELETE) + 1 app_settings (if any)
        QSet<QString> writeDocNames;
        for (const auto& w : writes) {
            const auto wo = w.toObject();
            const QString name = wo.contains(u"delete"_s) ? wo.value(u"delete"_s).toString()
                                                          : wo.value(u"update"_s).toObject().value(u"name"_s).toString();
            QVERIFY(!writeDocNames.contains(name)); // No duplicate doc writes in single Firestore commit
            writeDocNames.insert(name);
        }

        engine.resetDefaultsForTesting();
        db.close();
    }

    void testExistingDbBackfillAndWildcardPermissions() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"existing.db"_s), u"SyncPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);
        QVERIFY(database::seeders::SeederRunner::seedDemo().ok);

        // Simulate an existing DB that had data before sync_outbox was ever flushed
        QVERIFY(db.exec(u"DELETE FROM sync_outbox;"_s).ok);
        QVERIFY(db.exec(u"DELETE FROM app_settings WHERE key='db_sync_id';"_s).ok);

        auto& engine = core::sync::FirestoreSyncEngine::instance();
        QCOMPARE(engine.pendingCount(), 0);
        const QString syncId = engine.ensureDbSyncId();
        QVERIFY(syncId.startsWith(u"myslip-"_s));
        // Backfill must enqueue all pre-existing seeded rows
        QVERIFY(engine.pendingCount() > 40);

        // Verify wildcard permission matching
        modules::auth::SessionRecord sess;
        sess.loggedIn = true;
        sess.permissions = {u"salary.*"_s};
        modules::auth::AuthService::setCurrentSession(sess);
        QVERIFY(modules::auth::AuthService::hasPermission(u"salary.view"_s));
        QVERIFY(modules::auth::AuthService::hasPermission(u"salary.pdf.download"_s));
        QVERIFY(modules::auth::AuthService::hasPermission(u"salary.delete_all"_s));
        QVERIFY(!modules::auth::AuthService::hasPermission(u"system.delete_all"_s));

        sess.permissions = {u"*"_s};
        modules::auth::AuthService::setCurrentSession(sess);
        QVERIFY(modules::auth::AuthService::hasPermission(u"system.delete_all"_s));
        QVERIFY(modules::auth::AuthService::hasPermission(u"master.corp.manage"_s));

        modules::auth::AuthService::setCurrentSession({});
        db.close();
    }

    void testBidirectionalPullFromFirestore() {
        QTemporaryDir tmp;
        QVERIFY(tmp.isValid());
        auto& db = database::DatabaseManager::instance();
        QVERIFY(db.open(tmp.filePath(u"bidir.db"_s), u"SyncPass123!"_s).ok);
        QVERIFY(database::MigrationRunner::runMigrations().ok);

        core::sync::FirestoreServiceAccount sa;
        sa.projectId = u"hndgs-test"_s;
        sa.clientEmail = u"sync@hndgs-test.iam.gserviceaccount.com"_s;
        sa.privateKeyPem = generateTestRsaPrivateKeyPem();

        auto mockUnique = std::make_unique<MockFirestoreTransport>();
        auto* mock = mockUnique.get();
        mock->online = true;

        auto& engine = core::sync::FirestoreSyncEngine::instance();
        engine.setServiceAccountForTesting(sa);
        engine.setTransportForTesting(std::move(mockUnique));
        const QString syncId = engine.ensureDbSyncId();

        // Seed 2 corporations + 1 child branch on c1 locally and push them so they are SYNCED
        QVERIFY(db.execPrepared(u"INSERT INTO corporations(id, code, name) VALUES('c1', 'C1', 'Old Name');"_s, {}).ok);
        QVERIFY(db.execPrepared(u"INSERT INTO branches(id, corporation_id, code, name) VALUES('b1', 'c1', 'HO', 'Pusat');"_s, {}).ok);
        QVERIFY(db.execPrepared(u"INSERT INTO corporations(id, code, name) VALUES('c2', 'C2', 'To Delete');"_s, {}).ok);
        QVERIFY(engine.flushOnce());
        QCOMPARE(engine.pendingCount(), 0);

        const QString rootUrl =
            u"https://firestore.googleapis.com/v1/projects/hndgs-test/databases/(default)/documents/databases/%1"_s.arg(
                syncId);

        // 1. Mismatched db_filename must reject pull
        const QJsonObject badMeta{
            {u"fields"_s, core::sync::FirestoreSyncEngine::toFirestoreFields(QJsonObject{
                              {u"app_target"_s, QStringLiteral(SALARYREPORT_APP_TARGET)},
                              {u"db_filename"_s, u"other.db"_s},
                          })},
        };
        mock->getRoutes.insert(rootUrl + u"?pageSize"_s, {404, {}, {}, 0, 0});
        mock->getRoutes.insert(rootUrl, {200, QJsonDocument(badMeta).toJson(QJsonDocument::Compact), {}, 0, 64});
        QVERIFY(!engine.pullOnce());

        // 2. Matching app_target & db_filename: update c1 remotely & remove c2 remotely
        const QJsonObject goodMeta{
            {u"fields"_s, core::sync::FirestoreSyncEngine::toFirestoreFields(QJsonObject{
                              {u"app_target"_s, QStringLiteral(SALARYREPORT_APP_TARGET)},
                              {u"db_filename"_s, u"bidir.db"_s},
                          })},
        };
        const QJsonObject corpList{
            {u"documents"_s,
             QJsonArray{QJsonObject{
                 {u"name"_s, u"projects/hndgs-test/databases/(default)/documents/databases/%1/corporations/c1"_s.arg(
                                 syncId)},
                 {u"fields"_s, core::sync::FirestoreSyncEngine::toFirestoreFields(QJsonObject{
                                   {u"id"_s, u"c1"_s},
                                   {u"code"_s, u"C1"_s},
                                   {u"name"_s, u"Edited In Firestore"_s},
                               })},
             }}},
        };
        const QJsonObject branchList{
            {u"documents"_s,
             QJsonArray{QJsonObject{
                 {u"name"_s,
                  u"projects/hndgs-test/databases/(default)/documents/databases/%1/branches/b1"_s.arg(syncId)},
                 {u"fields"_s, core::sync::FirestoreSyncEngine::toFirestoreFields(QJsonObject{
                                   {u"id"_s, u"b1"_s},
                                   {u"corporation_id"_s, u"c1"_s},
                                   {u"code"_s, u"HO"_s},
                                   {u"name"_s, u"Pusat"_s},
                               })},
             }}},
        };
        mock->getRoutes.insert(rootUrl + u"/corporations"_s,
                               {200, QJsonDocument(corpList).toJson(QJsonDocument::Compact), {}, 0, 128});
        mock->getRoutes.insert(rootUrl + u"/branches"_s,
                               {200, QJsonDocument(branchList).toJson(QJsonDocument::Compact), {}, 0, 128});
        mock->getRoutes.insert(rootUrl, {200, QJsonDocument(goodMeta).toJson(QJsonDocument::Compact), {}, 0, 64});
        QVERIFY(engine.pullOnce());

        QString c1Name;
        int b1Count = 0;
        int c2Count = -1;
        db.query(u"SELECT name FROM corporations WHERE id='c1';"_s, {},
                 [&](sqlite3_stmt* s) { c1Name = database::DatabaseManager::colText(s, 0); });
        db.query(u"SELECT count(*) FROM branches WHERE id='b1';"_s, {},
                 [&](sqlite3_stmt* s) { b1Count = database::DatabaseManager::colInt(s, 0); });
        db.query(u"SELECT count(*) FROM corporations WHERE id='c2';"_s, {},
                 [&](sqlite3_stmt* s) { c2Count = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(c1Name, u"Edited In Firestore"_s);
        QCOMPARE(b1Count, 1); // Child branch must NOT be cascaded-deleted by UPSERT!
        QCOMPARE(c2Count, 0);
        // Pull must NOT bounce back into sync_outbox
        QCOMPARE(engine.pendingCount(), 0);

        // 3. Event-based ListenResponse processing (documentChange + documentDelete)
        const QJsonObject listenUpsert{
            {u"documentChange"_s,
             QJsonObject{
                 {u"document"_s,
                  QJsonObject{
                      {u"name"_s,
                       u"projects/hndgs-test/databases/(default)/documents/databases/%1/corporations/c1"_s.arg(syncId)},
                      {u"fields"_s, core::sync::FirestoreSyncEngine::toFirestoreFields(QJsonObject{
                                        {u"id"_s, u"c1"_s},
                                        {u"code"_s, u"C1"_s},
                                        {u"name"_s, u"Stream Event Updated"_s},
                                    })},
                  }},
             }},
        };
        QVERIFY(engine.applyListenResponse(listenUpsert));
        db.query(u"SELECT name FROM corporations WHERE id='c1';"_s, {},
                 [&](sqlite3_stmt* s) { c1Name = database::DatabaseManager::colText(s, 0); });
        QCOMPARE(c1Name, u"Stream Event Updated"_s);
        QCOMPARE(engine.pendingCount(), 0);

        const QJsonObject listenDelete{
            {u"documentDelete"_s,
             QJsonObject{
                 {u"document"_s,
                  u"projects/hndgs-test/databases/(default)/documents/databases/%1/branches/b1"_s.arg(syncId)},
             }},
        };
        QVERIFY(engine.applyListenResponse(listenDelete));
        db.query(u"SELECT count(*) FROM branches WHERE id='b1';"_s, {},
                 [&](sqlite3_stmt* s) { b1Count = database::DatabaseManager::colInt(s, 0); });
        QCOMPARE(b1Count, 0);
        QCOMPARE(engine.pendingCount(), 0);

        engine.resetDefaultsForTesting();
        db.close();
    }
};

QTEST_MAIN(FirestoreSyncTest)
#include "test_firestore_sync.moc"
