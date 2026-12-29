#include "ClassDocumentoNFe.h"
#include "ClassDanfe.h"
#include "ClassImagem.h"

using Tipo = ClassEventoNFe::Tipo;

ClassDocumentoNFe::ClassDocumentoNFe(ClassDatabase& database, const wxString& nota)
    : database(database), id(nota)
{
    const DataSet dados = database.Execute("SELECT n.modelo, n.situacao, n.id_empresa, n.id_pessoa, n.dest_email, n.serie, n.numero, n.chave, n.data_emissao, n.v_total, "
        "n.ambiente, p.nome, e.email_final, COALESCE(e.bobina, 80) FROM nota_fiscal n JOIN pessoa p ON p.id = n.id_empresa JOIN empresa e ON e.id_pessoa = n.id_empresa "
        "WHERE n.u_delete IS NULL AND n.id = " + database.Escapar(nota));
    if (dados.linhas.empty() || (dados.linhas[0][1] != "A" && dados.linhas[0][1] != "C" && dados.linhas[0][1] != "T")) {
        throw ERPException(L"A nota ainda não foi autorizada pela Sefaz.");
    }
    const std::vector<wxString>& linha = dados.linhas[0];
    wxString* const campos[] = { &modelo, &situacao, &empresa, &cliente, &email, &serie, &numero, &chave, &data, &total, &ambiente, &nome_empresa, &texto_final, &bobina };
    for (size_t i = 0; i < std::size(campos); i++) {
        *campos[i] = linha[i];
    }
}

std::unique_ptr<ClassDesenho> ClassDocumentoNFe::Danfe(void) const
{
    const DataSet logotipo = database.Execute("SELECT HEX(logotipo) FROM empresa WHERE logotipo IS NOT NULL AND id_pessoa = " + empresa);
    return ClassDanfe::Desenhar(ClassEmissorNFe::LerXML(database, id).xml, logotipo.linhas.empty() || logotipo.linhas[0][0].empty() ? wxImage() :
        ClassImagem::DoHex(logotipo.linhas[0][0]), situacao == "C", bobina == "58" ? 58 : 80);
}

std::unique_ptr<ClassDesenho> ClassDocumentoNFe::Evento(Tipo tipo) const
{
    const ClassEmissorNFe::Arquivo evento = ClassEventoNFe::LerXML(database, id, tipo);
    if (evento.xml.empty()) {
        throw ERPException(tipo == Tipo::Correcao ? L"Esta nota não tem carta de correção." : L"O XML do cancelamento desta nota não está no ERP.");
    }
    return ClassDanfe::DesenharEvento(ClassEmissorNFe::LerXML(database, id).xml, evento.xml);
}

ClassEmail::Mensagem ClassDocumentoNFe::Email(void) const
{
    if (situacao == "T") {
        throw ERPException(L"A nota ainda não foi autorizada pela Sefaz.");
    }
    ClassEmail::Mensagem mensagem;
    wxString enderecos = email;
    const DataSet da_pessoa = database.Execute("SELECT email FROM pessoa_email WHERE u_delete IS NULL AND id_pessoa = " + (cliente.empty() ? wxString("0") : cliente) +
        " ORDER BY padrao DESC, id");
    if (enderecos.empty() && !da_pessoa.linhas.empty()) {
        enderecos = da_pessoa.linhas[0][0];
    }
    mensagem.para = enderecos;
    mensagem.assunto = wxString::Format(L"%s%s %s de %s", situacao == "C" ? "Cancelamento da " : "", Nome(), numero, nome_empresa);

    const ClassEmissorNFe::Arquivo nota = ClassEmissorNFe::LerXML(database, id);
    mensagem.anexos = { { nota.nome, nota.xml }, { chave + "-danfe.pdf", Danfe()->PDF() } };
    bool carta = false, cancelamento = false;
    for (const Tipo tipo : { Tipo::Correcao, Tipo::Cancelamento }) {
        const ClassEmissorNFe::Arquivo evento = ClassEventoNFe::LerXML(database, id, tipo);
        if (!evento.xml.empty()) {
            (tipo == Tipo::Correcao ? carta : cancelamento) = true;
            mensagem.anexos.push_back({ evento.nome, evento.xml });
            mensagem.anexos.push_back({ wxString(evento.nome).BeforeLast('-') + ".pdf", Evento(tipo)->PDF() });
        }
    }

    mensagem.texto = wxString::Format(situacao == "C" ? L"Olá,\n\nA nota fiscal %s (%s) número %s, série %s, de %s, no valor de R$ %s, foi cancelada." :
        L"Olá,\n\nSegue a nota fiscal %s (%s) número %s, série %s, de %s, no valor de R$ %s.", modelo == "65" ? wxString(L"de consumidor eletrônica") :
        wxString(L"eletrônica"), Nome(), numero, serie,
        data.Mid(8, 2) + "/" + data.Mid(5, 2) + "/" + data.Left(4), ClassDanfe::Valor(total));
    if (carta && situacao != "C") {
        mensagem.texto += L"\n\nEla tem uma carta de correção, que vai junto.";
    }
    if (situacao != "C") {
        mensagem.texto += modelo == "65" ? L"\n\nO arquivo XML é o documento fiscal. O PDF (DANFE) é o que sai impresso, com o QR Code para consultar a nota." :
            L"\n\nO arquivo XML é o documento fiscal. O PDF (DANFE) serve para acompanhar a mercadoria e consultar a nota.";
    }
    else if (cancelamento) {
        mensagem.texto += L"\n\nO XML e o PDF do cancelamento vão junto com os da nota.";
    }
    mensagem.texto += L"\n\nChave de acesso: " + chave;
    if (ambiente == "2") {
        mensagem.texto += L"\n\nEsta é uma nota de teste, sem valor fiscal.";
    }
    mensagem.texto += "\n\n" + (texto_final.empty() ? nome_empresa : texto_final);
    return mensagem;
}

void ClassDocumentoNFe::Enviar(const ClassEmail::Mensagem& mensagem, const ClassEmail::Executor& executor) const
{
    ClassEmail::Enviar(ClassEmail::DaEmpresa(database, empresa), mensagem, executor);
    wxString texto = "Para: " + mensagem.para + "\nAssunto: " + mensagem.assunto;
    for (const ClassEmail::Anexo& anexo : mensagem.anexos) {
        texto += "\nAnexo: " + anexo.nome;
    }
    const wxString usuario = database.Usuario() ? wxString::Format("%lld", database.Usuario()) : wxString("NULL");
    try {
        database.Execute("INSERT INTO nota_fiscal_evento(id_nota_fiscal, ts_evento, tipo, sequencia, motivo, texto, u_insert, ts_insert) "
            "SELECT " + id + ", " + database.SqlAgora() + ", 'EMAIL', COUNT(*) + 1, 'E-mail enviado', " + database.Escapar(texto) + ", " + usuario +
            ", " + database.SqlAgora() + " FROM nota_fiscal_evento WHERE tipo = 'EMAIL' AND id_nota_fiscal = " + id);
    }
    catch (const ERPException& e) {
        throw ERPException(L"O e-mail foi enviado, mas não ficou no histórico da nota. Não precisa enviar de novo.\n\n" + e.Mensagem());
    }
}
