# 鏡頭手感與調整

修改專案根目錄的 `Config.hpp`，關閉舊遊戲，在根目錄執行 `.\build.cmd`，再開 `.\build\LastFortress.exe`。試手感時建議一次改一個值。

| 參數 | 預設值 | 怎麼調 |
| --- | --- | --- |
| scrollSpeed | 16 世界格／秒 | 方向鍵和邊緣捲動共用。改成 24，相同時間移動距離增加一半。 |
| dragSensitivity | 1.0 | 中鍵拖曳的畫面像素倍率。拖 100 px，視野同向移 100 px；調成 1.5 就移 150 px。使用正值可維持同向。 |
| edgePixels | 100 px | 從視窗邊緣往內計算的觸發寬度。常誤觸就調小；設 0 可關閉邊緣捲動。 |
| groundYScale | 0.8 | 地面每格高度相對寬度的比例。1.0 還原正方格。[視角比較](Projection.md) |
| initialScale | 32 px／世界格 | 初始放大倍率。調小可看見更多地圖。 |
| minScale、maxScale | 8、96 px／世界格 | 縮放範圍。請維持 0 < minScale ≤ initialScale ≤ maxScale。 |
| zoomStep | 1.25 | 每一格滾輪的縮放倍率，往反方向則除以此值。調到 1.1 可細調；須大於 1。 |

按住中鍵時，右拖看向右，下拖看向下。游標停止時鏡頭立即停止。鏡頭遇到地圖邊界會停住。拖曳期間暫停筆刷、滾輪縮放與其他捲動輸入；游標離開遊戲視窗或視窗失焦會結束拖曳，回來後重新按中鍵即可。游標可用行程受視窗大小限制。

中鍵位移按滑鼠回報的相對像素計算，同樣手勢在不同縮放下會移動相同的畫面像素。方向鍵與邊緣捲動則按世界格／秒計算。`hz` 是更新頻率，調移速時直接改 `scrollSpeed`。

參考所附 SC2GameData 的 core 模組。GameHotkeys.txt 將 CameraPush 綁到 MiddleMouseButton，GameStrings.txt 將它稱為 Drag Scroll 並列出 Drag Scroll Speed。本專案的同向拖曳依操作需求決定，表中的倍率與速度均為本地試玩初值。
