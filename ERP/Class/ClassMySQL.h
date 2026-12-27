#pragma once

#include "ClassDatabase.h"
#include "ConfigBanco.h"

struct st_mysql;

// Conexao com MySQL/MariaDB pela biblioteca libmariadb. Se ela nao estiver
// instalada na hora de compilar, o programa compila do mesmo jeito e
// Conectar() lanca uma excecao explicando o que falta.
class ClassMySQL : public ClassDatabase
{
public:
    explicit ClassMySQL(const ConfigBanco& config);
    ~ClassMySQL(void) override;
    ClassMySQL(const ClassMySQL&) = delete;
    ClassMySQL& operator=(const ClassMySQL&) = delete;

    void Conectar(void) override;
    void Desconectar(void) override;
    bool Conectado(void) const override { return mysql != nullptr; }
    DataSet Execute(const wxString& sql) override;
    wxString Escapar(const wxString& texto) const override;
    wxString SqlMinusculas(const wxString& expressao) const override
    {
        return "CONVERT(LOWER(" + expressao + ") USING utf8mb4) COLLATE utf8mb4_bin";
    }
    wxString SqlSemAcentos(const wxString& expressao) const override
    {
        return "CONVERT(" + expressao + " USING utf8mb4) COLLATE utf8mb4_unicode_ci";
    }
    wxString SqlInteiro(const wxString& expressao) const override { return "FLOOR(" + expressao + ")"; } // o CAST arredonda
    wxString SqlAgora(void) const override { return "NOW()"; }
    wxString SqlIniciarTransacao(void) const override { return "START TRANSACTION"; }
    TipoBanco Tipo(void) const override { return TipoBanco::MySQL; }
    wxString Descricao(void) const override;

protected:
    wxString SqlEstrutura(void) const override;
    wxString SqlUltimoId(void) const override { return "SELECT LAST_INSERT_ID()"; }

private:
    ConfigBanco config;
    st_mysql* mysql = nullptr;
};
