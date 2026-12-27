#pragma once

#include "FrameCadastro.h"

// CEST, da substituicao tributaria do ICMS, com a tabela oficial ja incluida (ver DadosImpostos.h).
class FrameCadastroCEST : public FrameCadastro
{
public:
    FrameCadastroCEST(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    void AntesDeGravar(Json& registro) override;
};
