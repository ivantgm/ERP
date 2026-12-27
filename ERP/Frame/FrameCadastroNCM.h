#pragma once

#include "FrameCadastro.h"

// Nomenclatura Comum do Mercosul, com a tabela oficial ja incluida (ver DadosNCM.h).
class FrameCadastroNCM : public FrameCadastro
{
public:
    FrameCadastroNCM(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
