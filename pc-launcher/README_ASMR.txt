ExoSpaceASMR.exe — パソコン全体の音に ExoSpace ASMR を掛けるための起動用アプリ

■ 最初に 1 回だけ
  1. VB-CABLE (無料) を入れて、パソコンを再起動します。
     https://vb-audio.com/Cable/ → Download → 中の VBCABLE_Setup_x64.exe を右クリック →「管理者として実行」
  2. Chrome か Edge が入っていることを確かめます。

■ 使い方
  1. ExoSpaceASMR.exe をダブルクリックします。
     初めての起動では「Windows によって PC が保護されました」と出ます。
     署名のない小さなアプリのためです。「詳細情報」→「実行」で進めてください。
  2. ExoSpace ASMR の画面が専用のウィンドウで開き、Windows の出力が CABLE Input に切り替わります。
     初回だけ、マイクの使用を「許可」してください (CABLE の音を受け取るためで、マイクの音は使いません)。
  3. あとは自動で始まります。ほかのアプリ・ゲーム・動画の音に空間処理が掛かります。
  4. 終わるときは、そのウィンドウを閉じるだけです。Windows の出力は元の機器に戻ります。

■ もし音が出なくなったら
  ・もう一度 ExoSpaceASMR.exe を起動して、ウィンドウを閉じてください。出力が元に戻ります。
  ・途中で電源が切れた時などは、次に Windows にサインインした時に自動で元に戻ります。
  ・それでも戻らない時は、タスクバー右下のスピーカーから、いつもの機器を選んでください。

■ DAC の周波数 (アップサンプリング)
  ・ExoSpace ASMR の画面の「DAC に送る周波数」で選べます (DAC が受けられる周波数だけが出ます)。
  ・選ぶと ExoSpaceASMR が Windows の DAC の設定を切り替えます。ウィンドウを閉じると元の設定に戻ります。
  ・初回だけ、ブラウザが「ExoSpaceASMR を開きますか?」と聞くので、「常に許可」にチェックを入れて「開く」を押してください。
  ・選んだ周波数は覚えておき、次に起動したときも使います。

■ 補足
  ・ExoSpace はふだん使っているブラウザ (Chrome か Edge) のウィンドウで開くので、機器ごとの設定・ヘッドホンEQ・音量そろえ・強調などの設定は、
    ブラウザで開く ExoSpace ASMR と共通です。
  ・音は 0.05 秒前後遅れます。動画では口の動きと声が少しずれます。
  ・CABLE Input と DAC は、Windows のサウンド設定でどちらも 48000 Hz にしておくのがおすすめです。
  ・排他モードや ASIO で DAC を直接使うアプリの音には掛かりません。
  ・覚えておく情報: %LOCALAPPDATA%\ExoSpacePC (元の出力機器の名前・DAC の周波数の設定)。
    ページから周波数を切り替えるため、exospace:// というリンクを ExoSpaceASMR で開く登録をしています (HKEY_CURRENT_USER\Software\Classes\exospace)。
    使わなくなったら、このフォルダーと ExoSpaceASMR.exe を消せば、ほぼ元どおりです (上の登録は残っても害はありません)。

■ 曲だけ聴くとき (ExoSpaceASMR-DAC.exe)
  ・パソコン全体の音は使わず、ExoSpace ASMR のライブラリの音源を聴くときは、ExoSpaceASMR-DAC.exe をダブルクリックします。
  ・Windows の出力はいつもの DAC のまま (CABLE には切り替えません)。VB-CABLE がなくても使えます。
  ・ExoSpace ASMR の画面が専用のウィンドウで開き、「音量」の欄に「DAC に送る周波数」が出ます。192 / 384 kHz などを選ぶと、
    DAC が切り替わり、ページが読み込み直されて、聴いていた音源が同じ位置で止まった状態に戻ります (▶ で続きから)。
    アップサンプリングは自動でオンになります。
  ・ウィンドウを閉じると、DAC の周波数は元の設定に戻ります。

■ ExoSpacePC.exe との違い
  ・中身は ExoSpacePC.exe と同じプログラムで、名前に ASMR が入っていると ExoSpace ASMR の画面を開きます (さらに DAC が入っていると、上の「曲だけ聴くとき」の動きになります)。
  ・ExoSpacePC.exe・ExoSpaceASMR.exe・ExoSpaceASMR-DAC.exe は、どれか 1 つしか同時には起動できません。
