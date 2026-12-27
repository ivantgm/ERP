#pragma once

#include "FrameCadastro.h"

// Naturezas de operacao: o texto, o tipo e a finalidade de cada nota.
class FrameCadastroNaturezaOperacao : public FrameCadastro
{
public:
    FrameCadastroNaturezaOperacao(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
