# Mothura Vocal (VST3)

ভোকাল মিক্স-মাস্টার প্লাগইন: Low Cut, Gate, Mud/Harshness EQ, De-Esser, Compressor + Leveler,
Warmth, Tone EQ, Doubler, Ping-pong Delay, Reverb, Limiter।

## Windows-এ বিল্ড (একবারই করতে হবে)
1. ইনস্টল করুন: Visual Studio Community (ইনস্টলের সময় "Desktop development with C++" টিক দিন),
   CMake (cmake.org, "Add to PATH" বেছে নিন), Git (git-scm.com)।
2. জিপ আনজিপ করে `build_windows.bat` ডাবল-ক্লিক করুন। প্রথমবার SDK নামাবে, তাই ইন্টারনেট লাগবে।
3. `build\VST3\Release\MothuraVocal.vst3` ফোল্ডারটি `C:\Program Files\Common Files\VST3`-এ কপি করুন।
4. DAW-তে প্লাগইন রিস্ক্যান করুন।

## কিছু ইনস্টল না করে (GitHub দিয়ে)
1. github.com-এ নতুন repository খুলে এই ফোল্ডারের সব ফাইল আপলোড করুন
   (`.github` ফোল্ডার সহ; ওয়েব আপলোডে বাদ পড়লে "Add file > Create new file"-এ
   নাম দিন `.github/workflows/build.yml` এবং ভেতরের লেখা পেস্ট করুন)।
2. Actions ট্যাব > Build VST3 শেষ হলে নিচের Artifacts থেকে Windows বা macOS ফাইল ডাউনলোড করুন।
3. macOS-এ: `~/Library/Audio/Plug-Ins/VST3`-এ রাখুন। আনসাইনড বলে আটকালে Terminal-এ
   `xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/MothuraVocal.vst3`

## ব্যবহার
ভোকাল ট্র্যাকের insert-এ লাগান। কাঁচা ভোকালের পিক মোটামুটি -12 থেকে -6 dB রাখুন।
1. প্রিসেট বাছুন: Folk Warm, Female Lead, Male Lead, Intimate, Big Chorus, Master Bus।
2. **Threshold**: Compression মিটার জোরালো অংশে প্রায় অর্ধেকের কম নড়বে (৪-৮ dB)।
3. **De-Ess**: "স/শ" কানে লাগলে বাড়ান; কথা তোতলা শোনালে কমান।
4. **Mud Cut / Body**: ঘোলা লাগলে Mud Cut কমান, পাতলা লাগলে Body বাড়ান।
5. **Reverb / Delay**: পুরো মিউজিকের সাথে শুনে ঠিক করুন, শুধু ভোকাল শুনে নয়।

দ্বৈত গানে দুই শিল্পীর আলাদা ট্র্যাকে আলাদা প্লাগইন দিন।
**Master Bus** প্রিসেট পুরো মিক্সের জন্য আলাদা ইনস্ট্যান্সে। রেফারেন্স গানের লাউডনেস প্রায়
-10 LUFS; Loudness নব বাড়িয়ে একটি LUFS মিটারে মিলিয়ে নিন। (Loudness-এর আগে সব প্রসেস হয়,
Output নবটি লিমিটারের পরে, তাই Output 0-এর উপরে তুললে ক্লিপ হতে পারে।)

## লাইসেন্স
VST3 SDK: Steinberg, MIT। VST হলো Steinberg Media Technologies GmbH-এর ট্রেডমার্ক।
