#pragma once

#include "ClassDatabase.h"
#include <vector>

// Uma mudanca na estrutura do banco. Depois de distribuida, nunca e editada:
// a proxima mudanca vira uma atualizacao nova, com o numero seguinte.
struct Atualizacao
{
    int numero;
    wxString descricao;
    wxString sqlite;             // comandos para o SQLite, separados por ";"
    std::vector<wxString> mysql; // comandos para o MySQL, um por item
    // Comandos que servem aos dois, executados depois dos acima. E uma funcao, para as listas
    // grandes so serem montadas quando a atualizacao for aplicada.
    std::vector<wxString> (*dados)(void) = nullptr;
};

// As listas ficam em Atualizacoes.cpp, em ordem de numero.
const std::vector<Atualizacao>& AtualizacoesERP(void);
const std::vector<Atualizacao>& AtualizacoesConfig(void);

// Aplica no banco conectado as atualizacoes que faltam. A tabela "atualizacao"
// guarda as que ele ja recebeu.
class ClassAtualizacao
{
public:
    ClassAtualizacao(ClassDatabase& database, const std::vector<Atualizacao>& lista)
        : database(database), lista(lista) {}

    // Lanca DatabaseException se o banco for mais novo que o programa, ou se for das
    // versoes de teste, em que a estrutura inicial era outra.
    std::vector<Atualizacao> Pendentes(void);

    // true se o banco ja tem tabelas, mas nenhuma atualizacao: pode ser de outro programa.
    bool BancoDeOutroPrograma(void);

    // No SQLite, uma atualizacao que falha e desfeita inteira. No MySQL,
    // create/alter/drop nao se desfazem.
    void Aplicar(void);

private:
    ClassDatabase& database;
    const std::vector<Atualizacao>& lista;

    bool ExisteControle(void);
    void AplicarPendentes(void);
    void AplicarUma(const Atualizacao& atualizacao);
    void IncluirDados(const Atualizacao& atualizacao);
    void Desfazer(void);
};
