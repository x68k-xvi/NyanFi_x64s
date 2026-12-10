object CvTxtEncDlg: TCvTxtEncDlg
  Left = 0
  Top = 0
  Anchors = [akRight, akBottom]
  BorderStyle = bsDialog
  Caption = #25991#23383#12467#12540#12489#12398#22793#25563
  ClientHeight = 151
  ClientWidth = 394
  Color = clBtnFace
  Font.Charset = DEFAULT_CHARSET
  Font.Color = clWindowText
  Font.Height = -12
  Font.Name = 'Segoe UI'
  Font.Style = []
  KeyPreview = True
  Position = poDesigned
  ShowHint = True
  OnClose = FormClose
  OnCreate = FormCreate
  OnKeyDown = FormKeyDown
  OnShow = FormShow
  TextHeight = 15
  object Label2: TLabel
    Left = 253
    Top = 11
    Width = 53
    Height = 18
    Alignment = taRightJustify
    AutoSize = False
    Caption = #25913#34892'(&R)'
    FocusControl = OutLnBrkComboBox
    WordWrap = True
  end
  object Label1: TLabel
    Left = 6
    Top = 11
    Width = 86
    Height = 18
    Alignment = taRightJustify
    AutoSize = False
    Caption = #20986#21147#12467#12540#12489'(&C)'
    FocusControl = OutCodeComboBox
    WordWrap = True
  end
  object CanButton: TButton
    Left = 306
    Top = 119
    Width = 80
    Height = 26
    Cancel = True
    Caption = #12461#12515#12531#12475#12523
    ModalResult = 2
    TabOrder = 5
  end
  object OutLnBrkComboBox: TComboBox
    Left = 310
    Top = 8
    Width = 75
    Height = 23
    Style = csDropDownList
    TabOrder = 1
  end
  object OutCodeComboBox: TComboBox
    Left = 95
    Top = 8
    Width = 145
    Height = 23
    Style = csDropDownList
    TabOrder = 0
    OnClick = OutCodeComboBoxClick
  end
  object OkButton: TButton
    Left = 210
    Top = 119
    Width = 80
    Height = 26
    Caption = #38283#22987
    Default = True
    ModalResult = 1
    TabOrder = 4
  end
  object BomCheckBox: TCheckBox
    Left = 310
    Top = 35
    Width = 79
    Height = 17
    Caption = 'BOM'#20184#12365
    TabOrder = 2
  end
  object DestLabel: TLabel
    Left = 8
    Top = 89
    Width = 378
    Height = 18
    AutoSize = False
    EllipsisPosition = epPathEllipsis
    ShowAccelChar = False
  end
  object CurrentCheckBox: TCheckBox
    Left = 8
    Top = 63
    Width = 378
    Height = 17
    Caption = #12459#12524#12531#12488#12391#22793#25563#65288#20803#12501#12449#12452#12523#12434#19978#26360#12365#65289#40#38#85#41
    TabOrder = 3
    OnClick = CurrentCheckBoxClick
  end
end
