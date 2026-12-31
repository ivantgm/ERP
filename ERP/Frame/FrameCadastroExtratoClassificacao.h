#pragma once

#include "FrameCadastro.h"

// Regras que classificam as linhas do extrato do banco por um pedaco do historico (ver ClassConciliacao).
class FrameCadastroExtratoClassificacao : public FrameCadastro
{
public:
    FrameCadastroExtratoClassificacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
