object FtpConnectDlg: TFtpConnectDlg
  Left = 0
  Top = 0
  HelpContext = 80
  BorderStyle = bsSizeable
  BorderIcons = [biSystemMenu, biMaximize]
  Caption = 'FTP'#25509#32154
  ClientHeight = 435
  ClientWidth = 700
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
  OnCloseQuery = FormCloseQuery
  OnCreate = FormCreate
  OnKeyDown = FormKeyDown
  OnResize = FormResize
  OnShow = FormShow
  TextHeight = 15
  object PageControl1: TPageControl
    Left = 0
    Top = 0
    Width = 700
    Height = 397
    ActivePage = HostSheet
    Align = alClient
    OwnerDraw = True
    TabOrder = 0
    TabWidth = 100
    OnDrawTab = PageControl1DrawTab
    object HostSheet: TTabSheet
      Caption = #12507#12473#12488
      object HostPanel: TPanel
        Left = 0
        Top = 0
        Width = 692
        Height = 367
        Align = alClient
        BevelOuter = bvNone
        TabOrder = 0
        object ButtonPanel: TPanel
          Left = 0
          Top = 329
          Width = 692
          Height = 38
          Align = alBottom
          BevelOuter = bvNone
          TabOrder = 2
          DesignSize = (
            692
            38)
          object AddMenuBtn: TButton
            Left = 8
            Top = 7
            Width = 52
            Height = 24
            Action = AddHostAction
            TabOrder = 0
          end
          object ChgMenuBtn: TButton
            Left = 62
            Top = 7
            Width = 52
            Height = 24
            Action = ChgHostAction
            TabOrder = 1
          end
          object DelMenuBtn: TButton
            Left = 116
            Top = 7
            Width = 52
            Height = 24
            Action = DelItemAction
            TabOrder = 2
          end
          object UpButton: TButton
            Left = 172
            Top = 7
            Width = 30
            Height = 24
            Action = UpItemAction
            TabOrder = 3
          end
          object DowButton: TButton
            Left = 204
            Top = 7
            Width = 30
            Height = 24
            Action = DownItemAction
            TabOrder = 4
          end
          object NewFolderBtn: TButton
            Left = 240
            Top = 7
            Width = 88
            Height = 24
            Action = NewFolderAction
            TabOrder = 5
          end
          object ImportBtn: TButton
            Left = 332
            Top = 7
            Width = 72
            Height = 24
            Caption = #21462#12426#36796#12415
            Hint = 'WinSCP '#12363' RLogin '#12398#25509#32154#35373#23450#12434#21462#12426#36796#12415#12414#12377
            TabOrder = 6
            OnClick = ImportBtnClick
          end
          object TermBtn: TButton
            Left = 514
            Top = 6
            Width = 80
            Height = 26
            Action = TermAction
            Anchors = [akTop, akRight]
            TabOrder = 7
          end
          object ConnectBtn: TButton
            Left = 602
            Top = 6
            Width = 80
            Height = 26
            Action = ConnectAction
            Anchors = [akTop, akRight]
            Default = True
            ModalResult = 1
            TabOrder = 8
          end
        end
        object LeftPanel: TPanel
          Left = 0
          Top = 0
          Width = 290
          Height = 329
          Align = alLeft
          BevelOuter = bvNone
          TabOrder = 0
          DesignSize = (
            290
            329)
          object FilterEdit: TEdit
            Left = 8
            Top = 8
            Width = 278
            Height = 23
            Anchors = [akLeft, akTop, akRight]
            TextHint = #21517#21069#12363#12450#12489#12524#12473#12391#32094#12426#36796#12415
            TabOrder = 0
            OnChange = FilterEditChange
            OnKeyDown = FilterEditKeyDown
          end
          object HostTree: TTreeView
            Left = 8
            Top = 36
            Width = 278
            Height = 289
            Anchors = [akLeft, akTop, akRight, akBottom]
            HideSelection = False
            Indent = 19
            PopupMenu = TreePopupMenu
            ReadOnly = True
            RightClickSelect = True
            TabOrder = 1
            OnChange = HostTreeChange
            OnCollapsed = HostTreeExpandChange
            OnCollapsing = HostTreeCollapsing
            OnDblClick = HostTreeDblClick
            OnDragDrop = HostTreeDragDrop
            OnDragOver = HostTreeDragOver
            OnExpanded = HostTreeExpandChange
            OnKeyDown = HostTreeKeyDown
            OnMouseDown = HostTreeMouseDown
          end
        end
        object HostSplitter: TSplitter
          Left = 290
          Top = 0
          Width = 5
          Height = 329
          AutoSnap = False
          MinSize = 150
          OnCanResize = HostSplitterCanResize
        end
        object RightPanel: TPanel
          Left = 295
          Top = 0
          Width = 397
          Height = 329
          Align = alClient
          BevelOuter = bvNone
          TabOrder = 1
          DesignSize = (
            397
            329)
          object Label2: TLabel
            Left = 189
            Top = 141
            Width = 57
            Height = 15
            Alignment = taRightJustify
            Caption = #25509#32154#26041#24335
          end
          object AnonyCheckBox: TCheckBox
            Left = 299
            Top = 77
            Width = 89
            Height = 17
            Anchors = [akTop, akRight]
            Caption = 'anonymous'
            TabOrder = 4
            OnClick = AnonyCheckBoxClick
          end
          object HostAddrEdit: TLabeledEdit
            Left = 68
            Top = 45
            Width = 324
            Height = 23
            Hint = ': '#12391#21306#20999#12387#12390#27161#28310#20197#22806#12398#12509#12540#12488#30058#21495#12434#25351#23450#21487#33021
            Anchors = [akLeft, akTop, akRight]
            EditLabel.Width = 39
            EditLabel.Height = 23
            EditLabel.Caption = #12450#12489#12524#12473
            LabelPosition = lpLeft
            TabOrder = 2
            Text = ''
          end
          object HostDirEdit: TLabeledEdit
            Left = 8
            Top = 190
            Width = 384
            Height = 23
            Anchors = [akLeft, akTop, akRight]
            EditLabel.Width = 110
            EditLabel.Height = 15
            EditLabel.Caption = #12507#12473#12488#38283#22987#12487#12451#12524#12463#12488#12522
            TabOrder = 8
            Text = ''
          end
          object UserIdEdit: TLabeledEdit
            Left = 68
            Top = 74
            Width = 218
            Height = 23
            Anchors = [akLeft, akTop, akRight]
            EditLabel.Width = 44
            EditLabel.Height = 23
            EditLabel.Caption = #12518#12540#12470'ID'
            LabelPosition = lpLeft
            TabOrder = 3
            Text = ''
          end
          object LocalDirEdit: TLabeledEdit
            Left = 8
            Top = 237
            Width = 346
            Height = 23
            Anchors = [akLeft, akTop, akRight]
            EditLabel.Width = 120
            EditLabel.Height = 15
            EditLabel.Caption = #12525#12540#12459#12523#38283#22987#12487#12451#12524#12463#12488#12522
            TabOrder = 9
            Text = ''
          end
          object RefDirBtn: TButton
            Tag = 100
            Left = 356
            Top = 238
            Width = 36
            Height = 22
            Anchors = [akTop, akRight]
            Caption = '...'
            TabOrder = 10
            OnClick = RefDirBtnClick
          end
          object PassWdEdit: TLabeledEdit
            Left = 68
            Top = 107
            Width = 218
            Height = 23
            Anchors = [akLeft, akTop, akRight]
            EditLabel.Width = 51
            EditLabel.Height = 23
            EditLabel.Caption = #12497#12473#12527#12540#12489
            LabelPosition = lpLeft
            PasswordChar = '*'
            TabOrder = 5
            Text = ''
          end
          object SyncLRCheckBox: TCheckBox
            Left = 8
            Top = 274
            Width = 182
            Height = 17
            Caption = #24038#21491#12487#12451#12524#12463#12488#12522#12398#21516#26399#22793#26356
            TabOrder = 11
          end
          object SSLComboBox: TComboBox
            Left = 250
            Top = 138
            Width = 142
            Height = 23
            Style = csDropDownList
            TabOrder = 7
            OnChange = SSLComboBoxChange
          end
          object KeyFileEdit: TLabeledEdit
            Left = 68
            Top = 302
            Width = 286
            Height = 23
            Hint = 'SFTP'#12391#37749#35469#35388#12434#20351#12358#22580#21512#12395#25351#23450
            Anchors = [akLeft, akTop, akRight]
            EditLabel.Width = 36
            EditLabel.Height = 23
            EditLabel.Caption = #31192#23494#37749
            LabelPosition = lpLeft
            TabOrder = 13
            Text = ''
          end
          object RefKeyBtn: TButton
            Left = 356
            Top = 303
            Width = 36
            Height = 22
            Hint = #21442#29031
            Anchors = [akTop, akRight]
            Caption = '...'
            TabOrder = 14
            OnClick = RefKeyBtnClick
          end
          object HostNameEdit: TLabeledEdit
            Left = 68
            Top = 12
            Width = 324
            Height = 23
            Anchors = [akLeft, akTop, akRight]
            EditLabel.Width = 43
            EditLabel.Height = 23
            EditLabel.Caption = #12507#12473#12488#21517
            LabelPosition = lpLeft
            TabOrder = 1
            Text = ''
          end
          object PasvCheckBox: TCheckBox
            Left = 68
            Top = 140
            Width = 97
            Height = 17
            Caption = 'PASV'#12514#12540#12489
            Checked = True
            State = cbChecked
            TabOrder = 6
          end
          object LastDirCheckBox: TCheckBox
            Left = 196
            Top = 274
            Width = 198
            Height = 17
            Caption = #20999#26029#26178#12398#12487#12451#12524#12463#12488#12522#12391#27425#22238#38283#22987
            TabOrder = 12
          end
        end
      end
    end
    object OptionSheet: TTabSheet
      Caption = #12458#12503#12471#12519#12531
      ImageIndex = 1
      object OptPanel: TPanel
        Left = 0
        Top = 0
        Width = 604
        Height = 367
        Align = alClient
        BevelOuter = bvNone
        TabOrder = 0
        DesignSize = (
          604
          367)
        object SndFindGroupBox: TGroupBox
          Left = 12
          Top = 203
          Width = 575
          Height = 108
          Caption = #36890#30693#38899
          TabOrder = 7
          DesignSize = (
            575
            108)
          object RefSndConnectBtn: TButton
            Left = 509
            Top = 18
            Width = 36
            Height = 22
            Hint = #21442#29031
            Anchors = [akTop, akRight]
            Caption = '...'
            TabOrder = 1
            OnClick = RefSoundBtnClick
          end
          object TestSndConnectBtn: TButton
            Left = 546
            Top = 18
            Width = 22
            Height = 22
            Hint = #12486#12473#12488#20877#29983
            Anchors = [akTop, akRight]
            Caption = '>'
            TabOrder = 2
            OnClick = TestSoundBtnClick
          end
          object SndConnectEdit: TLabeledEdit
            Left = 72
            Top = 18
            Width = 425
            Height = 23
            EditLabel.Width = 56
            EditLabel.Height = 23
            EditLabel.Caption = #12507#12473#12488#25509#32154
            LabelPosition = lpLeft
            TabOrder = 0
            Text = ''
          end
          object SndDisconEdit: TLabeledEdit
            Left = 72
            Top = 47
            Width = 425
            Height = 23
            EditLabel.Width = 56
            EditLabel.Height = 23
            EditLabel.Caption = #12507#12473#12488#20999#26029
            LabelPosition = lpLeft
            TabOrder = 3
            Text = ''
          end
          object TestSndDisconBtn: TButton
            Tag = 1
            Left = 546
            Top = 47
            Width = 22
            Height = 22
            Hint = #12486#12473#12488#20877#29983
            Anchors = [akTop, akRight]
            Caption = '>'
            TabOrder = 5
            OnClick = TestSoundBtnClick
          end
          object RefSndDisconBtn: TButton
            Tag = 1
            Left = 509
            Top = 47
            Width = 36
            Height = 22
            Hint = #21442#29031
            Anchors = [akTop, akRight]
            Caption = '...'
            TabOrder = 4
            OnClick = RefSoundBtnClick
          end
          object SndTransferEdit: TLabeledEdit
            Left = 72
            Top = 76
            Width = 425
            Height = 23
            EditLabel.Width = 52
            EditLabel.Height = 23
            EditLabel.Caption = #36578#36865#23436#20102
            LabelPosition = lpLeft
            TabOrder = 6
            Text = ''
          end
          object TestSndTransferBtn: TButton
            Tag = 2
            Left = 546
            Top = 76
            Width = 22
            Height = 22
            Hint = #12486#12473#12488#20877#29983
            Anchors = [akTop, akRight]
            Caption = '>'
            TabOrder = 8
            OnClick = TestSoundBtnClick
          end
          object RefSndTransferBtn: TButton
            Tag = 2
            Left = 509
            Top = 76
            Width = 36
            Height = 22
            Hint = #21442#29031
            Anchors = [akTop, akRight]
            Caption = '...'
            TabOrder = 7
            OnClick = RefSoundBtnClick
          end
        end
        object CipherInfoCheckBox: TCheckBox
          Left = 20
          Top = 326
          Width = 560
          Height = 17
          Hint = #26377#21177#12395#12377#12427#12392#12289'INI '#12501#12449#12452#12523#12384#12369#12391#12497#12473#12527#12540#12489#12434#24489#20803#12391#12365#12414#12377#12290#19981#23433#12394#22580#21512#12399#12289#31227#34892#12377#12427#12392#12365#12384#12369#26377#21177#12395#12375#12390#12367#12384#12373#12356
          Caption = 'PC '#31227#34892#29992#12395#12518#12540#12470#12540#21517#12392#12471#12473#12486#12512#12489#12521#12452#12502#12398#12471#12522#12450#12523#30058#21495#12434' INI '#12395#20445#23384#12377#12427
          TabOrder = 8
        end
        object TextFExtEdit: TLabeledEdit
          Left = 20
          Top = 98
          Width = 567
          Height = 23
          Anchors = [akLeft, akTop, akRight]
          EditLabel.Width = 167
          EditLabel.Height = 15
          EditLabel.Caption = #12486#12461#12473#12488#12514#12540#12489#12391#36578#36865#12377#12427#25313#24373#23376
          TabOrder = 2
          Text = ''
        end
        object UpKeepTimeCheckBox: TCheckBox
          Left = 302
          Top = 137
          Width = 280
          Height = 17
          Caption = #12450#12483#12503#12525#12540#12489#12501#12449#12452#12523#12398#12479#12452#12512#12473#12479#12531#12503#12434#32173#25345
          TabOrder = 4
        end
        object DlKeepTimeCheckBox: TCheckBox
          Left = 20
          Top = 137
          Width = 280
          Height = 17
          Caption = #12480#12454#12531#12525#12540#12489#12501#12449#12452#12523#12398#12479#12452#12512#12473#12479#12531#12503#12434#32173#25345
          TabOrder = 3
        end
        object AutoDisconGroupBox: TGroupBox
          Left = 274
          Top = 10
          Width = 221
          Height = 52
          Caption = #12450#12463#12486#12451#12499#12486#12451#12364#12394#12356#22580#21512#12398#33258#21205#20999#26029
          TabOrder = 1
          object Label1: TLabel
            Left = 152
            Top = 23
            Width = 13
            Height = 15
            Caption = #31186
          end
          object DisconTimeEdit: TLabeledEdit
            Left = 88
            Top = 20
            Width = 60
            Height = 23
            Alignment = taRightJustify
            EditLabel.Width = 58
            EditLabel.Height = 23
            EditLabel.Caption = #12479#12452#12512#12450#12454#12488
            LabelPosition = lpLeft
            NumbersOnly = True
            TabOrder = 0
            Text = ''
          end
        end
        object LogResCheckBox: TCheckBox
          Left = 302
          Top = 160
          Width = 280
          Height = 17
          Caption = #12507#12473#12488#12363#12425#12398#24540#31572#12513#12483#12475#12540#12472#12434#12525#12464#12395#34920#31034
          TabOrder = 6
        end
        object UpToLowerCheckBox: TCheckBox
          Left = 20
          Top = 160
          Width = 280
          Height = 17
          Caption = #12501#12449#12452#12523#21517#12434#23567#25991#23383#21270#12375#12390#12450#12483#12503#12525#12540#12489#12377#12427
          TabOrder = 5
        end
        object RemoteGroupBox: TGroupBox
          Left = 12
          Top = 10
          Width = 250
          Height = 52
          Caption = #12522#12514#12540#12488#20596
          TabOrder = 0
          object RSide0Btn: TRadioButton
            Left = 8
            Top = 22
            Width = 65
            Height = 17
            Caption = #12459#12524#12531#12488
            TabOrder = 0
          end
          object RSide1Btn: TRadioButton
            Left = 87
            Top = 22
            Width = 60
            Height = 17
            Caption = #24038
            TabOrder = 1
          end
          object RSide2Btn: TRadioButton
            Left = 168
            Top = 22
            Width = 60
            Height = 17
            Caption = #21491
            TabOrder = 2
          end
        end
      end
    end
    object TermSheet: TTabSheet
      Caption = #31471#26411
      ImageIndex = 2
      object TermPanel: TPanel
        Left = 0
        Top = 0
        Width = 692
        Height = 367
        Align = alClient
        BevelOuter = bvNone
        TabOrder = 0
        DesignSize = (
          692
          367)
        object TermPathEdit: TLabeledEdit
          Left = 104
          Top = 16
          Width = 534
          Height = 23
          Anchors = [akLeft, akTop, akRight]
          EditLabel.Width = 60
          EditLabel.Height = 23
          EditLabel.Caption = #23455#34892#12501#12449#12452#12523
          LabelPosition = lpLeft
          TabOrder = 0
          Text = ''
        end
        object RefTermBtn: TButton
          Left = 644
          Top = 17
          Width = 36
          Height = 22
          Hint = #21442#29031
          Anchors = [akTop, akRight]
          Caption = '...'
          TabOrder = 1
          OnClick = RefTermBtnClick
        end
        object PresetLabel: TLabel
          Left = 62
          Top = 54
          Width = 36
          Height = 15
          Alignment = taRightJustify
          Caption = #12402#12394#24418
        end
        object TermPresetComboBox: TComboBox
          Left = 104
          Top = 50
          Width = 200
          Height = 23
          Style = csDropDownList
          TabOrder = 2
          OnChange = TermPresetComboBoxChange
        end
        object TermPrmPassEdit: TLabeledEdit
          Left = 104
          Top = 84
          Width = 576
          Height = 23
          Anchors = [akLeft, akTop, akRight]
          EditLabel.Width = 60
          EditLabel.Height = 23
          EditLabel.Caption = #12497#12473#12527#12540#12489#35469#35388
          LabelPosition = lpLeft
          TabOrder = 3
          Text = ''
        end
        object TermPrmKeyEdit: TLabeledEdit
          Left = 104
          Top = 114
          Width = 576
          Height = 23
          Anchors = [akLeft, akTop, akRight]
          EditLabel.Width = 60
          EditLabel.Height = 23
          EditLabel.Caption = #37749#35469#35388
          LabelPosition = lpLeft
          TabOrder = 4
          Text = ''
        end
        object TermSendPassCheckBox: TCheckBox
          Left = 104
          Top = 148
          Width = 420
          Height = 17
          Hint = #28193#12375#12383#12497#12473#12527#12540#12489#12399#12289#21516#12376'PC'#12398#20182#12398#12503#12525#12475#12473#12363#12425#12467#12510#12531#12489#12521#12452#12531#12392#12375#12390#35501#12417#12414#12377
          Caption = #12497#12473#12527#12540#12489#12434#31471#26411#12477#12501#12488#12395#28193#12377' ($W)'
          TabOrder = 5
        end
        object TermHelpLabel1: TLabel
          Left = 104
          Top = 180
          Width = 300
          Height = 15
          Caption = #26360#24335': $H '#12450#12489#12524#12473' ($A '#12399' IPv6 '#12395' [ ] '#12434#20184#12369#12427')  $P '#12509#12540#12488'  $U '#12518#12540#12470#12540'ID'
        end
        object TermHelpLabel2: TLabel
          Left = 104
          Top = 200
          Width = 300
          Height = 15
          Caption = '$W '#12497#12473#12527#12540#12489'  $K '#31192#23494#37749'  $N '#12507#12473#12488#21517'  $$ '#12399' $'
        end
        object TermHelpLabel3: TLabel
          Left = 104
          Top = 220
          Width = 300
          Height = 15
          Caption = '{ } '#12391#22258#12435#12384#37096#20998#12399#12289#20013#12398#20516#12364#31354#12394#12425#30465#12365#12414#12377
        end
      end
    end
  end
  object BottomPanel: TPanel
    Left = 0
    Top = 397
    Width = 700
    Height = 38
    Align = alBottom
    BevelOuter = bvNone
    TabOrder = 1
    DesignSize = (
      700
      38)
    object SaveCloseBtn: TButton
      Left = 478
      Top = 6
      Width = 120
      Height = 26
      Anchors = [akTop, akRight]
      Caption = #20445#23384#12375#12390#38281#12376#12427
      ModalResult = 6
      TabOrder = 0
    end
    object CancelBtn: TButton
      Left = 606
      Top = 6
      Width = 80
      Height = 26
      Anchors = [akTop, akRight]
      Cancel = True
      Caption = #12461#12515#12531#12475#12523
      ModalResult = 2
      TabOrder = 1
    end
  end
  object ActionList1: TActionList
    Left = 536
    Top = 40
    object AddHostAction: TAction
      Caption = #36861#21152
      OnExecute = AddHostActionExecute
      OnUpdate = HostItemActionUpdate
    end
    object ChgHostAction: TAction
      Caption = #22793#26356
      OnExecute = ChgHostActionExecute
      OnUpdate = ChgHostActionUpdate
    end
    object ConnectAction: TAction
      Caption = #25509#32154
      OnExecute = ConnectActionExecute
      OnUpdate = ConnectActionUpdate
    end
    object DelItemAction: TAction
      Caption = #21066#38500
      OnExecute = DelItemActionExecute
      OnUpdate = DelItemActionUpdate
    end
    object UpItemAction: TAction
      Caption = #8593
      OnExecute = UpItemActionExecute
      OnUpdate = UpItemActionUpdate
    end
    object DownItemAction: TAction
      Caption = #8595
      OnExecute = DownItemActionExecute
      OnUpdate = DownItemActionUpdate
    end
    object NewFolderAction: TAction
      Caption = #26032#35215#12501#12457#12523#12480
      OnExecute = NewFolderActionExecute
      OnUpdate = NewFolderActionUpdate
    end
    object RenameItemAction: TAction
      Caption = #21517#21069#12398#22793#26356
      OnExecute = RenameItemActionExecute
      OnUpdate = DelItemActionUpdate
    end
    object TermAction: TAction
      Caption = #31471#26411
      Hint = #20837#21147#27396#12398#25509#32154#20808#12434#31471#26411#12477#12501#12488#12391#38283#12365#12414#12377' (SFTP)'
      OnExecute = TermActionExecute
      OnUpdate = TermActionUpdate
    end
  end
  object TreePopupMenu: TPopupMenu
    Left = 592
    Top = 40
    object NewFolderItem: TMenuItem
      Action = NewFolderAction
    end
    object RenameItem: TMenuItem
      Action = RenameItemAction
    end
    object DeleteItem: TMenuItem
      Action = DelItemAction
    end
  end
  object ImportPopupMenu: TPopupMenu
    Left = 592
    Top = 96
    object ImportWinScpItem: TMenuItem
      Caption = 'WinSCP (WinSCP.ini)...'
      OnClick = ImportWinScpItemClick
    end
    object ImportRLoginItem: TMenuItem
      Caption = 'RLogin (RLogin.ini)...'
      OnClick = ImportRLoginItemClick
    end
  end
  object DragScrollTimer: TTimer
    Enabled = False
    Interval = 80
    OnTimer = DragScrollTimerTimer
    Left = 648
    Top = 40
  end
end
