# O que falta no manual

O manual está pausado desde 26/12/2026. Foi atualizado a pedido em 27/12/2026 e continua pausado: só mude de novo quando o ivan pedir.
Até lá, cada etapa anota aqui, em poucas linhas, o que mudou para o usuário: a tela, o menu e o que ela faz de novo.

O manual já inclui tudo até 27/12/2026, com as etapas 1 a 4 e 8 do cadastro de produtos, o estoque e a tela Sobre.

## Mudanças

- Ferramentas > Experimentais > Conversor de Schemas NF-e: abre o pacote de schemas da NF-e, mostra os campos da nota e o grupo de cada CST, compara com um pacote anterior e grava o catálogo em JSON. O botão Completar layout leva os tamanhos e as opções do catálogo para um layout. É uma ferramenta de desenvolvimento.
- Operações > Notas fiscais: rascunho de NF-e e NFC-e, com dados do cliente, endereços de entrega e de retirada, se forem outros, itens, frete e volumes, pagamento, observações, notas referenciadas e totais. No item, os campos de cada imposto mudam conforme o CST ou CSOSN escolhido.
- Impostos da nota: o ERP escolhe a regra da família tributária do produto e calcula ICMS, ST, Difal, IPI, PIS, Cofins, IBS, CBS e Imposto Seletivo enquanto se digita. O campo mudado à mão fica com o nome em laranja e não é mais calculado, até ser apagado. Se faltar uma regra ou uma alíquota, o ERP avisa.
- Permissão nova, em Operações: Mudar os impostos da nota à mão. Nos grupos que já existem, começa desmarcada.
- Alíquotas do IBS e da CBS: campo Cobrado do cliente, e o período de janeiro e fevereiro de 2027. Empresas, aba Fiscal: campos ICMS sem IBS e CBS na base e Preço de venda já tem IBS e CBS. Com este marcado, o item da nota tem o campo Preço com IBS e CBS, que é o que o cliente paga, e o ERP calcula o valor unitário sem os dois. Famílias tributárias, nas regras: alíquota do Imposto Seletivo.
- Emitir NF-e, por enquanto só em homologação: botão Emitir na nota, que envia para a Sefaz e mostra se foi autorizada ou o motivo da rejeição. Sem resposta, a nota fica Enviada, e Emitir consulta antes de enviar de novo. Botões Salvar XML e Comunicação, que mostra tudo o que foi enviado e recebido. A aba Eventos passou a se chamar Autorização.
- Permissão nova, em Operações: Emitir as notas fiscais. Nos grupos que já existem, começa desmarcada.
- Empresas: botões Testar Sefaz e Comunicação. Na aba Emissão de notas, com Homologação marcada, os campos Simulador da Sefaz e Certificado do simulador. Ao gravar, o ERP confere se a senha é a do certificado e avisa se ele está vencido ou é de outro CNPJ.
- Localizar notas: por cliente, documento, empresa, situação e número. Nota já enviada não pode ser alterada nem excluída. Ao excluir uma que já tem número, o ERP avisa se ele vai ficar sem uso.
- DANFE, na nota autorizada: abre na tela, com zoom, e dali se imprime ou se salva em PDF. Segue o modelo novo, da reforma tributária.
- Botão E-mail na nota: envia o XML e o DANFE em PDF para o cliente e, se houver, a carta de correção e o cancelamento. Dá para mudar o endereço, o texto e os anexos antes de enviar. Cada envio fica no Histórico, na aba Autorização, junto com as cartas de correção e o cancelamento.
- Botão Mais na nota: Fazer carta de correção, Cancelar a nota, Ver a carta de correção, Ver o cancelamento, Salvar XML e Comunicação com a Sefaz. Os dois últimos eram botões.
- Permissão nova, em Operações: Cancelar as notas e fazer carta de correção. Nos grupos que já existem, começa desmarcada.
- Empresas: a aba Fiscal foi dividida em duas. Os campos da NF-e, da NFC-e e do certificado passaram para a aba Emissão de notas. Abas novas: Logotipo, que sai no DANFE, e Envio de e-mail, com a conta que envia as notas, uma cópia para outro endereço e o texto do fim da mensagem. O botão Testar e-mail envia uma mensagem para a própria conta.
- CFOP da nota: para um cliente de outro estado, o ERP usa a regra de fora do estado (CFOP 6). Só fica dentro do estado (CFOP 5) se o consumidor compra na loja e leva a mercadoria, sem frete por conta da empresa e sem outro local de entrega. O ERP avisa se a regra da família tem o CFOP trocado.
- Item da nota: campos Chave da nota de origem e Item na nota de origem, para a devolução. Saem no XML e no DANFE. A nota de origem vai nos itens ou na aba Referências, e não nas duas.
- Emitir NFC-e, por enquanto só em homologação: o mesmo botão Emitir. Autorizada, o DANFE em bobina, com o QR Code, abre para imprimir. Se o valor pago passar do total, o troco é calculado. Empresas, aba Emissão de notas: campo Papel da NFC-e (80 ou 58 mm).
- Contingência da NFC-e: se a Sefaz não responder, o ERP oferece emitir em contingência, que também fica no botão Mais. A nota sai em duas vias, e uma faixa no alto da tela avisa quantas falta transmitir, com o botão Transmitir agora. O prazo é o primeiro dia útil depois da emissão. A NFC-e não tem carta de correção, e o prazo para cancelar é de 30 minutos.

## Imagens

- As de `produto`, `gerar-grade`, `movimento-estoque` e `saldo-estoque` foram feitas no Linux. As outras são do Windows. Para o lançamento, refaça todas no mesmo sistema.
