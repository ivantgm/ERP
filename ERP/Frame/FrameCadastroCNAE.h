#pragma once

#include "FrameCadastro.h"

// Atividades economicas, com as subclasses do IBGE ja incluidas (ver DadosFiscais.h).
class FrameCadastroCNAE : public FrameCadastro
{
public:
    FrameCadastroCNAE(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
