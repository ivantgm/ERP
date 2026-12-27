#pragma once

#include "FrameCadastro.h"

// Classificacao do Imposto Seletivo (cClassTribIS), com a tabela oficial ja incluida (ver DadosFiscais.h).
class FrameCadastroClassTribIS : public FrameCadastro
{
public:
    FrameCadastroClassTribIS(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
