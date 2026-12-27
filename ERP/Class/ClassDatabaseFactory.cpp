#include "ClassDatabaseFactory.h"
#include "ClassMySQL.h"
#include "ClassSQLite.h"
#include "Util.h"
#include <wx/filename.h>

std::shared_ptr<ClassDatabase> ClassDatabaseFactory::Criar(const ConfigBanco& config)
{
    std::shared_ptr<ClassDatabase> database;
    if (config.tipo == TipoBanco::MySQL) {
        database = std::make_shared<ClassMySQL>(config);
    }
    else {
        // Caminho relativo parte da pasta do programa, nao da pasta atual.
        wxFileName arquivo(config.sqlite_arquivo);
        arquivo.MakeAbsolute(PastaPrograma());
        database = std::make_shared<ClassSQLite>(arquivo.GetFullPath());
    }
    database->SetConexao(config.id);
    return database;
}
