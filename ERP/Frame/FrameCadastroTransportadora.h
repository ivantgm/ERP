#pragma once

#include "FrameCadastroPessoa.h"

// Transportadoras: uma pessoa mais os campos da tabela transportadora. O layout diz
// que herda de pessoa (ver "herda" em ClassEstrutura).
class FrameCadastroTransportadora : public FrameCadastroPessoa
{
public:
    FrameCadastroTransportadora(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
};
