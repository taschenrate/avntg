package org.telegram.avntg;

import android.app.AlertDialog;
import android.content.Context;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.BaseAdapter;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ListView;
import android.widget.TextView;
import android.widget.Toast;

import org.telegram.messenger.AndroidUtilities;
import org.telegram.messenger.LocaleController;
import org.telegram.messenger.MessageObject;
import org.telegram.messenger.MessagesController;
import org.telegram.messenger.R;
import org.telegram.messenger.UserObject;
import org.telegram.tgnet.TLRPC;
import org.telegram.ui.ActionBar.ActionBar;
import org.telegram.ui.ActionBar.ActionBarMenu;
import org.telegram.ui.ActionBar.ActionBarMenuItem;
import org.telegram.ui.ActionBar.BaseFragment;
import org.telegram.ui.ChatActivity;
import org.telegram.ui.Components.AvatarDrawable;
import org.telegram.ui.Components.BackupImageView;
import org.telegram.ui.Components.LayoutHelper;

import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.Set;

public class AvnTgColdArchiveActivity extends BaseFragment {

    private static final int MENU_OTHER = 1;
    private static final int SUB_PIN = 10;
    private static final int SUB_TOGGLE_HIDE_BAR = 11;

    private final List<Entry> entries = new ArrayList<>();
    private ListView listView;
    private TextView emptyView;
    private ArchiveAdapter adapter;

    private static final class Entry {
        long dialogId;
        TLRPC.User user;
        TLRPC.Chat chat;
        String title;
        String preview;
        String timeText;
        int unreadCount;
        long sortDate;
    }

    private void reloadEntries() {
        entries.clear();
        AvnTgConfig cfg = AvnTgConfig.get();
        if (cfg == null) {
            return;
        }
        MessagesController mc = MessagesController.getInstance(currentAccount);
        Set<String> rawIds = cfg.getColdArchiveDialogIds();
        for (String s : rawIds) {
            long did;
            try {
                did = Long.parseLong(s);
            } catch (NumberFormatException ignored) {
                continue;
            }
            Entry e = new Entry();
            e.dialogId = did;
            if (did > 0) {
                e.user = mc.getUser(did);
                e.title = e.user != null ? UserObject.getUserName(e.user) : ("Чат " + did);
            } else {
                e.chat = mc.getChat(-did);
                e.title = (e.chat != null && !TextUtils.isEmpty(e.chat.title)) ? e.chat.title : ("Чат " + did);
            }
            TLRPC.Dialog dialog = mc.dialogs_dict.get(did);
            if (dialog != null) {
                e.unreadCount = dialog.unread_count;
                e.sortDate = dialog.last_message_date;
                if (dialog.last_message_date > 0) {
                    e.timeText = LocaleController.stringForMessageListDate(dialog.last_message_date);
                }
            } else {
                e.timeText = "";
            }
            ArrayList<MessageObject> msgs = mc.dialogMessage.get(did);
            if (msgs != null && !msgs.isEmpty() && msgs.get(0) != null && msgs.get(0).messageText != null) {
                e.preview = msgs.get(0).messageText.toString().replace('\n', ' ');
            } else {
                e.preview = "Скрыт в суб-архиве";
            }
            entries.add(e);
        }
        Collections.sort(entries, (a, b) -> Long.compare(b.sortDate, a.sortDate));

        if (actionBar != null) {
            actionBar.setSubtitle(entries.isEmpty() ? "Пусто" : (entries.size() + " чатов"));
        }
        if (emptyView != null) {
            emptyView.setVisibility(entries.isEmpty() ? View.VISIBLE : View.GONE);
        }
        if (listView != null) {
            listView.setVisibility(entries.isEmpty() ? View.GONE : View.VISIBLE);
        }
        if (adapter != null) {
            adapter.notifyDataSetChanged();
        }
    }

    private void openChat(long dialogId) {
        Bundle args = new Bundle();
        if (dialogId > 0) {
            args.putLong("user_id", dialogId);
        } else {
            args.putLong("chat_id", -dialogId);
        }
        presentFragment(new ChatActivity(args));
    }

    private void showEntryOptions(Context ctx, Entry e) {
        String[] actions = new String[]{"Открыть чат", "Вернуть из суб-архива"};
        new AlertDialog.Builder(ctx, AlertDialog.THEME_DEVICE_DEFAULT_DARK)
                .setTitle(e.title)
                .setItems(actions, (d, which) -> {
                    if (which == 0) {
                        openChat(e.dialogId);
                    } else {
                        AvnTgColdArchive.toggleFreeze(e.dialogId);
                        reloadEntries();
                        Toast.makeText(ctx, "Чат возвращён из суб-архива", Toast.LENGTH_SHORT).show();
                    }
                })
                .setNegativeButton("Отмена", null)
                .show();
    }

    @Override
    public View createView(Context context) {
        AvnTgConfig.init(context);

        actionBar.setBackButtonImage(R.drawable.ic_ab_back);
        actionBar.setTitle("Суб-архив");
        actionBar.setBackgroundColor(AvnTgTheme.withAlphaPercent(AvnTgTheme.COLOR_GLASS_SURFACE, 82));
        ActionBarMenu menu = actionBar.createMenu();
        ActionBarMenuItem other = menu.addItem(MENU_OTHER, R.drawable.ic_ab_other);
        other.addSubItem(SUB_PIN, "PIN-код суб-архива");
        other.addSubItem(SUB_TOGGLE_HIDE_BAR, "Скрыть/показать плашку в Архиве");

        actionBar.setActionBarMenuOnItemClick(new ActionBar.ActionBarMenuOnItemClick() {
            @Override
            public void onItemClick(int id) {
                if (id == -1) {
                    finishFragment();
                } else if (id == SUB_PIN) {
                    AvnTgColdArchive.showSetPinDialog(context);
                } else if (id == SUB_TOGGLE_HIDE_BAR) {
                    AvnTgConfig cfg = AvnTgConfig.get();
                    if (cfg != null) {
                        boolean hidden = !cfg.isColdArchiveHidden();
                        cfg.setColdArchiveHidden(hidden);
                        Toast.makeText(context,
                                hidden ? "Плашка скрыта из Архива (вход через Настройки AvnGram)"
                                        : "Плашка снова показана в Архиве",
                                Toast.LENGTH_SHORT).show();
                    }
                }
            }
        });

        FrameLayout root = new FrameLayout(context);
        root.setBackgroundColor(AvnTgTheme.COLOR_BG);

        listView = new ListView(context);
        listView.setDivider(null);
        listView.setDividerHeight(0);
        adapter = new ArchiveAdapter(context);
        listView.setAdapter(adapter);
        listView.setOnItemClickListener((parent, view, position, id) -> {
            if (position >= 0 && position < entries.size()) {
                openChat(entries.get(position).dialogId);
            }
        });
        listView.setOnItemLongClickListener((parent, view, position, id) -> {
            if (position >= 0 && position < entries.size()) {
                showEntryOptions(context, entries.get(position));
                return true;
            }
            return false;
        });
        root.addView(listView, LayoutHelper.createFrame(LayoutHelper.MATCH_PARENT, LayoutHelper.MATCH_PARENT));

        emptyView = new TextView(context);
        emptyView.setText("Суб-архив пуст\n\nЧаты, отправленные сюда через меню чата -> «В суб-архив», скрываются из основного списка и обычного Архива.");
        emptyView.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
        emptyView.setTextSize(14f);
        emptyView.setGravity(Gravity.CENTER);
        int pad = AndroidUtilities.dp(32);
        emptyView.setPadding(pad, pad, pad, pad);
        root.addView(emptyView, LayoutHelper.createFrame(LayoutHelper.MATCH_PARENT, LayoutHelper.MATCH_PARENT));

        reloadEntries();
        fragmentView = root;
        return fragmentView;
    }

    @Override
    public void onResume() {
        super.onResume();
        reloadEntries();
    }

    private final class ArchiveAdapter extends BaseAdapter {
        private final Context ctx;

        ArchiveAdapter(Context ctx) {
            this.ctx = ctx;
        }

        @Override
        public int getCount() {
            return entries.size();
        }

        @Override
        public Object getItem(int position) {
            return entries.get(position);
        }

        @Override
        public long getItemId(int position) {
            return entries.get(position).dialogId;
        }

        @Override
        public View getView(int position, View convertView, ViewGroup parent) {
            Entry e = entries.get(position);
            LinearLayout row = new LinearLayout(ctx);
            row.setOrientation(LinearLayout.VERTICAL);
            row.setBackgroundColor(AvnTgTheme.COLOR_SURFACE);

            LinearLayout content = new LinearLayout(ctx);
            content.setOrientation(LinearLayout.HORIZONTAL);
            content.setGravity(Gravity.CENTER_VERTICAL);
            content.setPadding(AndroidUtilities.dp(14), AndroidUtilities.dp(10), AndroidUtilities.dp(14), AndroidUtilities.dp(10));

            BackupImageView avatar = new BackupImageView(ctx);
            avatar.setRoundRadius(AndroidUtilities.dp(25));
            AvatarDrawable ad = new AvatarDrawable();
            if (e.user != null) {
                ad.setInfo(currentAccount, e.user);
                avatar.setForUserOrChat(e.user, ad);
            } else if (e.chat != null) {
                ad.setInfo(currentAccount, e.chat);
                avatar.setForUserOrChat(e.chat, ad);
            } else {
                ad.setInfo(e.dialogId, e.title, null);
                avatar.setImageDrawable(ad);
            }
            content.addView(avatar, LayoutHelper.createLinear(50, 50, 0, 0, 12, 0));

            LinearLayout textCol = new LinearLayout(ctx);
            textCol.setOrientation(LinearLayout.VERTICAL);

            LinearLayout topLine = new LinearLayout(ctx);
            topLine.setOrientation(LinearLayout.HORIZONTAL);
            topLine.setGravity(Gravity.CENTER_VERTICAL);

            TextView titleView = new TextView(ctx);
            titleView.setText(e.title);
            titleView.setTextColor(AvnTgTheme.COLOR_TEXT);
            titleView.setTextSize(15.5f);
            titleView.setTypeface(Typeface.DEFAULT_BOLD);
            titleView.setSingleLine(true);
            titleView.setEllipsize(TextUtils.TruncateAt.END);
            topLine.addView(titleView, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

            TextView timeView = new TextView(ctx);
            timeView.setText(e.timeText == null ? "" : e.timeText);
            timeView.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
            timeView.setTextSize(12f);
            topLine.addView(timeView);

            textCol.addView(topLine);

            LinearLayout bottomLine = new LinearLayout(ctx);
            bottomLine.setOrientation(LinearLayout.HORIZONTAL);
            bottomLine.setGravity(Gravity.CENTER_VERTICAL);
            LinearLayout.LayoutParams blp = new LinearLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.WRAP_CONTENT);
            blp.topMargin = AndroidUtilities.dp(3);
            bottomLine.setLayoutParams(blp);

            TextView previewView = new TextView(ctx);
            previewView.setText(e.preview);
            previewView.setTextColor(AvnTgTheme.COLOR_TEXT_MUTED);
            previewView.setTextSize(14f);
            previewView.setSingleLine(true);
            previewView.setEllipsize(TextUtils.TruncateAt.END);
            bottomLine.addView(previewView, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));

            if (e.unreadCount > 0) {
                TextView badge = new TextView(ctx);
                badge.setText(String.valueOf(e.unreadCount));
                badge.setTextColor(0xFFFFFFFF);
                badge.setTextSize(11.5f);
                badge.setTypeface(Typeface.DEFAULT_BOLD);
                badge.setGravity(Gravity.CENTER);
                badge.setPadding(AndroidUtilities.dp(7), AndroidUtilities.dp(2), AndroidUtilities.dp(7), AndroidUtilities.dp(2));
                GradientDrawable bg = new GradientDrawable();
                bg.setColor(AvnTgTheme.accent());
                bg.setCornerRadius(AndroidUtilities.dp(10));
                badge.setBackground(bg);
                bottomLine.addView(badge);
            }
            textCol.addView(bottomLine);
            content.addView(textCol, new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1f));
            row.addView(content);

            View divider = new View(ctx);
            divider.setBackgroundColor(AvnTgTheme.COLOR_DIVIDER);
            row.addView(divider, LayoutHelper.createLinear(LayoutHelper.MATCH_PARENT, 1, 76, 0, 0, 0));
            return row;
        }
    }
}
