#pragma once

#include "ClassException.h"
#include "ClassSQLite.h"
#include "ConfigBanco.h"
#include <vector>

// Conexoes cadastradas no config.db, um banco SQLite que fica na mesma pasta
// do executavel. As falhas sao informadas por ERPException.
class ClassConfig
{
public:
    // Abre o config.db e aplica as atualizacoes que faltarem. Se o arquivo ainda
    // nao existir, ele nasce pronto para usar, sem configurar nada: uma conexao com
    // um banco SQLite na pasta do programa e o login do administrador inicial salvo.
    ClassConfig(void);

    static wxString Arquivo(void);

    std::vector<ConfigBanco> Listar(void);

    // Inclui (id 0) ou altera.
    void Salvar(ConfigBanco& banco);
    void Excluir(long long id);
    void DefinirPadrao(long long id); // 0 = nenhuma

    // Login salvo de uma conexao. A senha e gravada com Proteger().
    LoginSalvo LerLogin(long long conexao);
    void SalvarLogin(long long conexao, const LoginSalvo& login);
    void EsquecerLogin(long long conexao);

private:
    ClassSQLite db;
};
