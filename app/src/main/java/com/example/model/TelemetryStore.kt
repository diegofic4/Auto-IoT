package com.example.model

import android.content.ContentValues
import android.content.Context
import android.database.sqlite.SQLiteDatabase
import android.database.sqlite.SQLiteOpenHelper
import java.util.UUID

data class SavedTelemetry(
    val recent: List<VehicleTelemetry> = emptyList(),
    val recovered: RecoveredTelemetryPage = RecoveredTelemetryPage()
)

data class RecoveredTelemetryPage(
    val readings: List<VehicleTelemetry> = emptyList(),
    val nextBefore: Long? = null
)

class TelemetryStore(context: Context) : SQLiteOpenHelper(
    context.applicationContext, "telemetria.db", null, 1
) {
    override fun onCreate(db: SQLiteDatabase) {
        db.execSQL(
            """CREATE TABLE readings (
               entry INTEGER PRIMARY KEY AUTOINCREMENT,
               id TEXT NOT NULL UNIQUE,
               received_at INTEGER NOT NULL,
               archived INTEGER NOT NULL,
               transport TEXT NOT NULL,
               json TEXT NOT NULL
            )"""
        )
    }

    override fun onUpgrade(db: SQLiteDatabase, oldVersion: Int, newVersion: Int) = Unit

    fun save(host: String, telemetry: VehicleTelemetry): Boolean =
        insert(writableDatabase, host, telemetry)

    fun saveRecovered(host: String, readings: List<VehicleTelemetry>): Int {
        if (readings.isEmpty()) return 0
        val db = writableDatabase
        db.beginTransaction()
        return try {
            val added = readings.count { insert(db, host, it) }
            db.setTransactionSuccessful()
            added
        } finally {
            db.endTransaction()
        }
    }

    private fun insert(db: SQLiteDatabase, host: String, telemetry: VehicleTelemetry): Boolean {
        val readingId = telemetry.readingId ?: UUID.randomUUID().toString()
        val values = ContentValues().apply {
            put("id", "$host/$readingId")
            put("received_at", telemetry.timestampEpochMs)
            put("archived", if (telemetry.archived) 1 else 0)
            put("transport", telemetry.sourceTransport)
            put("json", telemetry.rawJson)
        }
        return db.insertWithOnConflict(
            "readings", null, values, SQLiteDatabase.CONFLICT_IGNORE
        ) != -1L
    }

    fun history(limit: Int): SavedTelemetry = SavedTelemetry(
        recent = read(limit, null, null),
        recovered = recoveredPage(limit)
    )

    fun recoveredPage(limit: Int, before: Long? = null): RecoveredTelemetryPage {
        val entries = if (before == null) {
            read(limit + 1, "archived = 1", null)
        } else {
            read(limit + 1, "archived = 1 AND entry < ?", arrayOf(before.toString()))
        }
        val readings = entries.take(limit)
        return RecoveredTelemetryPage(
            readings,
            if (entries.size > limit) readings.last().sequenceNumber else null
        )
    }

    private fun read(limit: Int, where: String?, arguments: Array<String>?): List<VehicleTelemetry> {
        return readableDatabase.query(
            "readings", arrayOf("entry", "received_at", "transport", "json"),
            where, arguments, null, null,
            "entry DESC", limit.toString()
        ).use { cursor ->
            buildList {
                while (cursor.moveToNext()) {
                    VehicleTelemetryParser.parseJson(
                        cursor.getString(3), cursor.getString(2), cursor.getLong(0), cursor.getLong(1)
                    ).getOrNull()?.let { add(it) }
                }
            }
        }
    }
}
