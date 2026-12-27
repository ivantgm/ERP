#pragma once

#include "ClassDatabase.h"

struct sqlite3;

class ClassSQLite : public ClassDatabase
{
public:
    explicit ClassSQLite(const wxString& arquivo);
    ~ClassSQLite(void) override;
    ClassSQLite(const ClassSQLite&) = delete;
    ClassSQLite& operator=(const ClassSQLite&) = delete;

    void Conectar(void) override;
    void Desconectar(void) override;
    bool Conectado(void) const override { return db != nullptr; }
    DataSet Execute(const wxString& sql) override;
    wxString Escapar(const wxString& texto) const override;
    wxString SqlMinusculas(const wxString& expressao) const override { return "erp_minusculas(" + expressao + ")"; }
    wxString SqlSemAcentos(const wxString& expressao) const override { return "erp_sem_acentos(" + expressao + ")"; }
    wxString SqlInteiro(const wxString& expressao) const override { return "CAST(" + expressao + " AS INTEGER)"; }
    wxString SqlAgora(void) const override { return "datetime('now', 'localtime')"; }
    // Ja trava o banco para gravar, e o que for conferido antes de gravar nao muda.
    wxString SqlIniciarTransacao(void) const override { return "BEGIN IMMEDIATE"; }
    TipoBanco Tipo(void) const override { return TipoBanco::SQLite; }
    wxString FazerCopia(void) override;
    wxString Descricao(void) const override;

protected:
    wxString SqlEstrutura(void) const override;
    wxString SqlUltimoId(void) const override { return "SELECT last_insert_rowid()"; }

private:
    wxString arquivo;
    sqlite3* db = nullptr;
};
