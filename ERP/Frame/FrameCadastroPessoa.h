#pragma once

#include "FrameCadastro.h"

// Pessoas e empresas, com os enderecos, telefones e e-mails, um de cada como padrao, e a conta
// corrente, com os creditos e debitos, que outras partes do programa tambem vao alimentar. A
// quantidade de caracteres do CPF/CNPJ diz se e pessoa fisica ou juridica.
// E a base dos cadastros que herdam de pessoa, como o de transportadoras.
class FrameCadastroPessoa : public FrameCadastro
{
public:
    FrameCadastroPessoa(wxWindow* parent, std::shared_ptr<ClassDatabase> database);

protected:
    // Para os cadastros que herdam de pessoa, cada um com o seu layout.
    FrameCadastroPessoa(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database);

    std::unique_ptr<FramePesquisa> CriarPesquisaOrigem(void) override;
    std::unique_ptr<FramePesquisa> CriarPesquisa(void) override;
    // Confere a inscricao estadual e a da Suframa. Quem deriva e tem o seu chama este primeiro.
    void AntesDeGravar(Json& registro) override;
};
