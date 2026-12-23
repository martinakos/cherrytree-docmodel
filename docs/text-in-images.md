---
title: Text in images
nav_order: 7
---

# Text in images

CherryTree DocModel reads the text in your images, such as screenshots, scans and photos, so that search can find it. This is called OCR (optical character recognition). It runs on your computer, and your images are not sent anywhere.

This example shows all the text found in one image, with a box around each piece:

![A web page about a car rental, with a red box around each piece of text found in it](images/ocr-detections.png)

The boxes are here to show what is found. When you search, only the text that matches is highlighted. A few icons have a box too, because they were taken for text.

## Search

1. Choose **Search > Find in Multiple Nodes** (`Ctrl+Shift+F`).
2. Type the words to find.
3. Check that **Text in Images** is ticked.
4. Press **OK**.

![The search window, with Text in Images at the bottom](images/search-dialog.png)

Matches in images are marked **[Image OCR]** in the results. Click one to go to the image, where the matching text is highlighted.

![A search result found in the picture of an invoice](images/image-match.png)

## When images are read

Images are read in the background when you insert them and when you open a document. Reading a document with many images for the first time can take a while. You can keep working, and the result is saved with the document.

You can also start it yourself:

| To read | Use |
|:--|:--|
| Images that have not been read yet | **Tools > OCR All Images** |
| All images again | **Tools > Re-OCR All Images** |
| One image | Right-click it and choose **OCR This Image** |

## Check the result

Right-click an image and choose **Image Properties**. **Show OCR Text** shows the text that was found, and **Rescan OCR** reads the image again.

To see how many images of a node have been read, open its properties with `F2`.

Small, blurred or handwritten text may be missed or read wrongly.

## If the menu items are missing

The packages on the releases page include this feature. If you build the program from source, turn it on with `./build.sh ncnn`, or with the CMake option `-DUSE_NCNN=ON`.
